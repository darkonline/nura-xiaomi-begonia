// SPDX-License-Identifier: GPL-2.0
/*
 * dualgrab - time-matched frame pairs from two V4L2 capture nodes (the main
 * camera on CAMSV0 and the depth sensor on CAMSV1 of begonia), for stereo
 * calibration and depth.  Both streams run all the time; every INTERVAL ms
 * the next pair whose start-of-frame times differ by at most MAXSKEW us is
 * written to DIR/NNN-0.raw and DIR/NNN-1.raw (bytesused of each buffer) and
 * listed in DIR/pairs.txt.  DIR/format.txt gets width, height, bytesperline
 * and fourcc of both nodes.
 *   -t  a pair is taken for every line read on stdin instead of every INTERVAL
 *   -b  also the next frame of DEV0 as DIR/NNN-0b.raw (its start of frame is
 *       the 7th column of pairs.txt): how much the phone moved
 *
 *   dualgrab [-t] [-b] [-n PAIRS] [-i INTERVAL_MS] [-s MAXSKEW_US] [-d DELAY_MS] -o DIR
 *            DEV0 W0 H0 FOURCC0 DEV1 W1 H1 FOURCC1
 */
#include <errno.h>
#include <fcntl.h>
#include <linux/videodev2.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#define NBUF 4

struct cam {
	const char *dev;
	int fd;
	void *map[NBUF];
	size_t len[NBUF];
	struct v4l2_format f;
	int latest;		/* dequeued buffer kept as the newest frame */
	uint32_t used;
	uint64_t ts;		/* start of frame, us */
	uint32_t seq;
	unsigned frames;
};

static void die(const char *what, const char *dev)
{
	fprintf(stderr, "dualgrab: %s %s: %s\n", what, dev, strerror(errno));
	exit(1);
}

static uint64_t now_us(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (uint64_t)t.tv_sec * 1000000 + t.tv_nsec / 1000;
}

static uint32_t fourcc(const char *s)
{
	if (strlen(s) != 4) {
		fprintf(stderr, "dualgrab: fourcc must have 4 characters: %s\n", s);
		exit(2);
	}
	return v4l2_fourcc(s[0], s[1], s[2], s[3]);
}

static void cam_open(struct cam *c, const char *dev, unsigned w, unsigned h, uint32_t fmt)
{
	struct v4l2_requestbuffers rb = { .count = NBUF, .type = V4L2_BUF_TYPE_VIDEO_CAPTURE,
					  .memory = V4L2_MEMORY_MMAP };

	c->dev = dev;
	c->latest = -1;
	c->fd = open(dev, O_RDWR | O_NONBLOCK);
	if (c->fd < 0)
		die("open", dev);
	c->f.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
	c->f.fmt.pix.width = w;
	c->f.fmt.pix.height = h;
	c->f.fmt.pix.pixelformat = fmt;
	c->f.fmt.pix.field = V4L2_FIELD_NONE;
	if (ioctl(c->fd, VIDIOC_S_FMT, &c->f))
		die("S_FMT", dev);
	if (c->f.fmt.pix.width != w || c->f.fmt.pix.height != h || c->f.fmt.pix.pixelformat != fmt) {
		fprintf(stderr, "dualgrab: %s gave %ux%u %.4s\n", dev, c->f.fmt.pix.width,
			c->f.fmt.pix.height, (char *)&c->f.fmt.pix.pixelformat);
		exit(1);
	}
	if (ioctl(c->fd, VIDIOC_REQBUFS, &rb) || rb.count < 2)
		die("REQBUFS", dev);
	for (unsigned i = 0; i < rb.count && i < NBUF; i++) {
		struct v4l2_buffer b = { .index = i, .type = V4L2_BUF_TYPE_VIDEO_CAPTURE,
					 .memory = V4L2_MEMORY_MMAP };

		if (ioctl(c->fd, VIDIOC_QUERYBUF, &b))
			die("QUERYBUF", dev);
		c->len[i] = b.length;
		c->map[i] = mmap(NULL, b.length, PROT_READ, MAP_SHARED, c->fd, b.m.offset);
		if (c->map[i] == MAP_FAILED)
			die("mmap", dev);
		if (ioctl(c->fd, VIDIOC_QBUF, &b))
			die("QBUF", dev);
	}
}

static void requeue(struct cam *c, int idx)
{
	struct v4l2_buffer b = { .index = idx, .type = V4L2_BUF_TYPE_VIDEO_CAPTURE,
				 .memory = V4L2_MEMORY_MMAP };

	if (ioctl(c->fd, VIDIOC_QBUF, &b))
		die("QBUF", c->dev);
}

static void drain(struct cam *c)
{
	for (;;) {
		struct v4l2_buffer b = { .type = V4L2_BUF_TYPE_VIDEO_CAPTURE,
					 .memory = V4L2_MEMORY_MMAP };

		if (ioctl(c->fd, VIDIOC_DQBUF, &b)) {
			if (errno == EAGAIN)
				return;
			die("DQBUF", c->dev);
		}
		if (c->latest >= 0)
			requeue(c, c->latest);
		c->latest = b.index;
		c->used = b.bytesused;
		c->ts = (uint64_t)b.timestamp.tv_sec * 1000000 + b.timestamp.tv_usec;
		c->seq = b.sequence;
		c->frames++;
	}
}

static void save(const char *dir, unsigned n, const char *k, struct cam *c)
{
	char p[512];
	int fd;
	const char *d = c->map[c->latest];
	size_t left = c->used;

	snprintf(p, sizeof(p), "%s/%03u-%s.raw", dir, n, k);
	fd = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	if (fd < 0)
		die("create", p);
	while (left) {
		ssize_t r = write(fd, d, left);

		if (r < 0)
			die("write", p);
		d += r;
		left -= r;
	}
	close(fd);
}

int main(int argc, char **argv)
{
	unsigned pairs = 30, interval = 1500, maxskew = 8000, delay = 1000, n = 0;
	int trig = 0, nextb = 0, want = 0, wantb = 0;
	uint32_t bseq = 0;
	char pend[160];
	const char *dir = NULL;
	struct cam c[2] = { 0 };
	int opt, type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
	uint64_t next, t0;
	char p[512];
	FILE *list, *fmt;

	while ((opt = getopt(argc, argv, "tbn:i:s:d:o:")) != -1) {
		switch (opt) {
		case 't': trig = 1; break;
		case 'b': nextb = 1; break;
		case 'n': pairs = atoi(optarg); break;
		case 'i': interval = atoi(optarg); break;
		case 's': maxskew = atoi(optarg); break;
		case 'd': delay = atoi(optarg); break;
		case 'o': dir = optarg; break;
		default: goto usage;
		}
	}
	if (!dir || argc - optind != 8) {
usage:
		fprintf(stderr, "usage: dualgrab [-t] [-b] [-n PAIRS] [-i INTERVAL_MS] [-s MAXSKEW_US] [-d DELAY_MS] "
			"-o DIR DEV0 W0 H0 FOURCC0 DEV1 W1 H1 FOURCC1\n");
		return 2;
	}
	for (int k = 0; k < 2; k++)
		cam_open(&c[k], argv[optind + 4 * k], atoi(argv[optind + 4 * k + 1]),
			 atoi(argv[optind + 4 * k + 2]), fourcc(argv[optind + 4 * k + 3]));
	snprintf(p, sizeof(p), "%s/format.txt", dir);
	fmt = fopen(p, "w");
	if (!fmt)
		die("create", p);
	for (int k = 0; k < 2; k++)
		fprintf(fmt, "%d %s %u %u %u %.4s\n", k, c[k].dev, c[k].f.fmt.pix.width, c[k].f.fmt.pix.height,
			c[k].f.fmt.pix.bytesperline, (char *)&c[k].f.fmt.pix.pixelformat);
	fclose(fmt);
	snprintf(p, sizeof(p), "%s/pairs.txt", dir);
	list = fopen(p, "w");
	if (!list)
		die("create", p);
	for (int k = 0; k < 2; k++)
		if (ioctl(c[k].fd, VIDIOC_STREAMON, &type))
			die("STREAMON", c[k].dev);
	t0 = now_us();
	next = t0 + delay * 1000ULL;
	while (n < pairs || wantb) {
		struct pollfd pf[3] = { { c[0].fd, POLLIN, 0 }, { c[1].fd, POLLIN, 0 },
					{ trig ? 0 : -1, POLLIN, 0 } };
		int r = poll(pf, 3, 2000);

		if (r < 0 && errno != EINTR)
			die("poll", "");
		if (r == 0) {
			fprintf(stderr, "dualgrab: no frames for 2 s (%u, %u so far)\n", c[0].frames, c[1].frames);
			return 1;
		}
		for (int k = 0; k < 2; k++)
			if (pf[k].revents & POLLIN)
				drain(&c[k]);
		if (trig && (pf[2].revents & (POLLIN | POLLHUP))) {
			char line[64];
			ssize_t got = read(0, line, sizeof(line));

			if (got <= 0)
				break;
			want = 1;
		}
		if (wantb && c[0].latest >= 0 && c[0].seq != bseq) {
			save(dir, n - 1, "0b", &c[0]);
			fprintf(list, "%s %llu %u\n", pend, (unsigned long long)c[0].ts, c[0].seq);
			fflush(list);
			printf("pair %u %s\n", n - 1, pend);
			fflush(stdout);
			wantb = 0;
			continue;
		}
		if (wantb || (trig ? !want : now_us() < next) || c[0].latest < 0 || c[1].latest < 0)
			continue;
		{
			int64_t skew = (int64_t)c[0].ts - (int64_t)c[1].ts;

			if (skew < 0 ? -skew > maxskew : skew > maxskew)
				continue;
			save(dir, n, "0", &c[0]);
			save(dir, n, "1", &c[1]);
			snprintf(pend, sizeof(pend), "%03u %llu %llu %lld %u %u", n,
				 (unsigned long long)c[0].ts, (unsigned long long)c[1].ts,
				 (long long)skew, c[0].seq, c[1].seq);
			if (nextb) {
				wantb = 1;
				bseq = c[0].seq;
			} else {
				fprintf(list, "%s\n", pend);
				fflush(list);
				printf("pair %u skew %lld us\n", n, (long long)skew);
				fflush(stdout);
			}
			n++;
			want = 0;
			next = now_us() + interval * 1000ULL;
		}
	}
	for (int k = 0; k < 2; k++)
		ioctl(c[k].fd, VIDIOC_STREAMOFF, &type);
	printf("frames: %u and %u in %.1f s\n", c[0].frames, c[1].frames, (now_us() - t0) / 1e6);
	fclose(list);
	return 0;
}
