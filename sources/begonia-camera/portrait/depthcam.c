// SPDX-License-Identifier: GPL-2.0
/*
 * depthcam - the depth sensor (GC5035) of begonia for the portrait mode of the
 * camera app: streams the second CAMSV block (camsv1=1) next to the camera
 * app's main camera, adjusts its own exposure, keeps the last RING frames
 * with their start-of-frame times (CLOCK_MONOTONIC, the clock of the main
 * camera frames too) and on request writes the one closest to a time.
 *
 *   depthcam VIDEO SUBDEV SOCKET [RING [WATCH_PID]]
 *
 * SOCKET is a Unix stream socket; one command per line:
 *   save TIME_NS PATH   -> "ok FRAME_NS DELTA_US EXPOSURE GAIN" (PATH: raw
 *                          little-endian 16-bit RGGB, 1296x972, 14-bit scale)
 *   quit                -> exits
 * The video node and the sensor's link to it are set up by the caller.
 * With WATCH_PID the helper exits when that process (the camera app) is gone.
 */
#include <errno.h>
#include <fcntl.h>
#include <linux/v4l2-controls.h>
#include <linux/videodev2.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/un.h>
#include <unistd.h>

#define W 1296
#define H 972
#define NBUF 4
#define BLACK 1024
#define FULL 16383

struct frame {
	uint64_t ts_ns;
	uint16_t *pix;		/* W*H, compact */
};

static volatile sig_atomic_t stop;
static int vfd, sfd;
static void *map[NBUF];
static uint32_t bpl;
static int exposure = 600, gain = 256;
static const int emax = 1992, gmin = 256, gmax = 4096;

static void on_signal(int s)
{
	(void)s;
	stop = 1;
}

static void die(const char *what)
{
	fprintf(stderr, "depthcam: %s: %s\n", what, strerror(errno));
	exit(1);
}

static void set_ctrls(void)
{
	struct v4l2_ext_control c[2] = {
		{ .id = V4L2_CID_EXPOSURE, .value = exposure },
		{ .id = V4L2_CID_ANALOGUE_GAIN, .value = gain },
	};
	struct v4l2_ext_controls cs = { .which = V4L2_CTRL_WHICH_CUR_VAL, .count = 2, .controls = c };

	if (ioctl(sfd, VIDIOC_S_EXT_CTRLS, &cs))
		fprintf(stderr, "depthcam: controls: %s\n", strerror(errno));
}

/* 98th percentile of the green sites (black removed, 0..1), every 4th row */
static double level(const uint16_t *p)
{
	static uint32_t hist[1024];
	uint32_t n = 0, acc = 0;

	memset(hist, 0, sizeof(hist));
	for (int y = 0; y < H; y += 4)
		for (int x = 1; x < W; x += 2) {	/* RGGB: G at odd x of even rows */
			int v = p[y * W + x] - BLACK;

			hist[v < 0 ? 0 : v >= FULL - BLACK ? 1023 : v * 1024 / (FULL - BLACK)]++;
			n++;
		}
	for (int i = 0; i < 1024; i++) {
		acc += hist[i];
		if (acc >= n * 0.98)
			return (i + 0.5) / 1024.0;
	}
	return 1.0;
}

/* the gentle exposure step of viewfinder.py: exposure first, then gain */
static int adjust(double v)
{
	double k, tot, exp;
	int g = gain, old_e = exposure, old_g = gain;

	if (v >= 0.65 && v <= 0.9)
		return 0;
	k = v < 0.98 ? 0.78 / (v < 0.02 ? 0.02 : v) : 0.5;
	if (k > 4)
		k = 4;
	if (k < 0.25)
		k = 0.25;
	tot = (double)exposure * gain * k;
	exp = tot / gain;
	if (exp > emax)
		exp = emax;
	if (exp < 8)
		exp = 8;
	if (exp >= emax && g < gmax) {
		g = tot / emax;
		if (g > gmax)
			g = gmax;
	} else if (exp < emax / 4 && g > gmin) {
		g = tot / emax * 4;
		if (g < gmin)
			g = gmin;
		exp = tot / g;
		if (exp > emax)
			exp = emax;
	}
	exposure = (int)exp / 4 * 4;
	if (exposure < 4)
		exposure = 4;
	gain = g;
	if (exposure == old_e && gain == old_g)
		return 0;
	set_ctrls();
	return 1;
}

static int serve(int c, struct frame *ring, int nring, int filled)
{
	char line[600], path[512];
	unsigned long long t;
	ssize_t n = read(c, line, sizeof(line) - 1);
	int best = -1;
	int64_t bd = 0;
	FILE *f;

	if (n <= 0)
		return -1;
	line[n] = 0;
	if (!strncmp(line, "quit", 4)) {
		stop = 1;
		return -1;
	}
	if (sscanf(line, "save %llu %511s", &t, path) != 2) {
		dprintf(c, "err usage: save TIME_NS PATH\n");
		return 0;
	}
	for (int i = 0; i < filled && i < nring; i++) {
		int64_t d = (int64_t)ring[i].ts_ns - (int64_t)t;

		if (d < 0)
			d = -d;
		if (best < 0 || d < bd) {
			best = i;
			bd = d;
		}
	}
	if (best < 0) {
		dprintf(c, "err no frames yet\n");
		return 0;
	}
	f = fopen(path, "wb");
	if (!f || fwrite(ring[best].pix, 2, W * H, f) != W * H || fclose(f)) {
		dprintf(c, "err write %s: %s\n", path, strerror(errno));
		return 0;
	}
	dprintf(c, "ok %llu %lld %d %d\n", (unsigned long long)ring[best].ts_ns,
		(long long)(((int64_t)ring[best].ts_ns - (int64_t)t) / 1000), exposure, gain);
	return 0;
}

int main(int argc, char **argv)
{
	struct v4l2_format f = { .type = V4L2_BUF_TYPE_VIDEO_CAPTURE };
	struct v4l2_requestbuffers rb = { .count = NBUF, .type = V4L2_BUF_TYPE_VIDEO_CAPTURE,
					  .memory = V4L2_MEMORY_MMAP };
	struct sockaddr_un a = { .sun_family = AF_UNIX };
	int type = V4L2_BUF_TYPE_VIDEO_CAPTURE, lfd, client = -1, nring, head = 0, filled = 0;
	unsigned frames = 0;
	int settle = 0;
	pid_t watch = 0;
	struct frame *ring;

	if (argc < 4) {
		fprintf(stderr, "usage: depthcam VIDEO SUBDEV SOCKET [RING [WATCH_PID]]\n");
		return 2;
	}
	nring = argc > 4 ? atoi(argv[4]) : 24;
	if (nring < 2 || nring > 64)
		nring = 24;
	if (argc > 5)
		watch = atoi(argv[5]);
	signal(SIGTERM, on_signal);
	signal(SIGINT, on_signal);
	signal(SIGPIPE, SIG_IGN);
	ring = calloc(nring, sizeof(*ring));
	for (int i = 0; i < nring; i++)
		if (!ring || !(ring[i].pix = malloc(W * H * 2)))
			die("memory");
	vfd = open(argv[1], O_RDWR | O_NONBLOCK);
	if (vfd < 0)
		die(argv[1]);
	sfd = open(argv[2], O_RDWR);
	if (sfd < 0)
		die(argv[2]);
	f.fmt.pix.width = W;
	f.fmt.pix.height = H;
	f.fmt.pix.pixelformat = V4L2_PIX_FMT_SRGGB14;
	f.fmt.pix.field = V4L2_FIELD_NONE;
	if (ioctl(vfd, VIDIOC_S_FMT, &f))
		die("S_FMT");
	if (f.fmt.pix.width != W || f.fmt.pix.height != H || f.fmt.pix.pixelformat != V4L2_PIX_FMT_SRGGB14) {
		fprintf(stderr, "depthcam: node gave %ux%u\n", f.fmt.pix.width, f.fmt.pix.height);
		return 1;
	}
	bpl = f.fmt.pix.bytesperline;
	if (ioctl(vfd, VIDIOC_REQBUFS, &rb) || rb.count < 3)
		die("REQBUFS");
	for (unsigned i = 0; i < rb.count && i < NBUF; i++) {
		struct v4l2_buffer b = { .index = i, .type = type, .memory = V4L2_MEMORY_MMAP };

		if (ioctl(vfd, VIDIOC_QUERYBUF, &b))
			die("QUERYBUF");
		map[i] = mmap(NULL, b.length, PROT_READ, MAP_SHARED, vfd, b.m.offset);
		if (map[i] == MAP_FAILED)
			die("mmap");
		if (ioctl(vfd, VIDIOC_QBUF, &b))
			die("QBUF");
	}
	set_ctrls();
	lfd = socket(AF_UNIX, SOCK_STREAM, 0);
	if (lfd < 0)
		die("socket");
	snprintf(a.sun_path, sizeof(a.sun_path), "%s", argv[3]);
	unlink(a.sun_path);
	if (bind(lfd, (struct sockaddr *)&a, sizeof(a)) || listen(lfd, 2))
		die(argv[3]);
	chmod(a.sun_path, 0600);
	if (ioctl(vfd, VIDIOC_STREAMON, &type))
		die("STREAMON");
	printf("depthcam: streaming %s, %d frames kept\n", argv[1], nring);
	fflush(stdout);
	while (!stop) {
		struct pollfd pf[3] = { { vfd, POLLIN, 0 }, { lfd, POLLIN, 0 }, { client, POLLIN, 0 } };
		int r = poll(pf, 3, 2000);

		if (r < 0) {
			if (errno == EINTR)
				continue;
			die("poll");
		}
		if (r == 0) {
			fprintf(stderr, "depthcam: no frames for 2 s (%u so far)\n", frames);
			break;
		}
		if (watch > 0 && frames % 15 == 0 && kill(watch, 0) && errno == ESRCH) {
			printf("depthcam: process %d is gone\n", (int)watch);
			break;
		}
		if (pf[0].revents & POLLIN) {
			struct v4l2_buffer b = { .type = type, .memory = V4L2_MEMORY_MMAP };

			while (!ioctl(vfd, VIDIOC_DQBUF, &b)) {
				struct frame *fr = &ring[head];
				const uint8_t *src = map[b.index];

				for (int y = 0; y < H; y++)
					memcpy(fr->pix + y * W, src + (size_t)y * bpl, W * 2);
				fr->ts_ns = (uint64_t)b.timestamp.tv_sec * 1000000000ULL +
					    (uint64_t)b.timestamp.tv_usec * 1000ULL;
				head = (head + 1) % nring;
				if (filled < nring)
					filled++;
				if (ioctl(vfd, VIDIOC_QBUF, &b))
					die("QBUF");
				frames++;
				if (settle > 0)
					settle--;
				else if (frames % 2 == 0 && adjust(level(fr->pix)))
					settle = 3;	/* new exposure reaches the frames after ~2 */
			}
			if (errno != EAGAIN)
				die("DQBUF");
		}
		if (pf[1].revents & POLLIN) {
			int c = accept(lfd, NULL, NULL);

			if (c >= 0) {
				if (client >= 0)
					close(client);
				client = c;
			}
		}
		if (client >= 0 && (pf[2].revents & (POLLIN | POLLHUP)))
			if (serve(client, ring, nring, filled) < 0) {
				close(client);
				client = -1;
			}
	}
	ioctl(vfd, VIDIOC_STREAMOFF, &type);
	unlink(a.sun_path);
	printf("depthcam: %u frames\n", frames);
	return 0;
}
