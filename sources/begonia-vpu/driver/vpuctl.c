// SPDX-License-Identifier: GPL-2.0
/*
 * vpuctl: test tool for /dev/vpu (MT6785 VPU driver).
 *
 *   vpuctl list                     algorithms of the VPU image
 *   vpuctl ksample [W H [core]]     run vpu_flo_d2d_ksample on a test image, check
 *   vpuctl bench N [core]           N ksample runs, timing
 *   vpuctl log CORE                 the firmware log of the last command
 *   vpuctl run ALGO W H BPP FMT NBUF [CORE [SETT...]]
 *                                   generic probe: NBUF buffers (port i, one
 *                                   plane, stride W*BPP, 4 MiB guard after
 *                                   each), buffer 0 = gradient, the others
 *                                   0x55; SETT = int32 settings; reports which
 *                                   bytes changed; VPUDUMP=prefix saves the
 *                                   planes to prefix.N, VPUIN=file loads buffer 0
 *
 * Buffers are memfd + /dev/udmabuf dma-bufs.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <linux/udmabuf.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#include "mt6785_vpu_uapi.h"

static int vpu = -1;

static void die(const char *what)
{
	perror(what);
	exit(1);
}

/* a dma-buf of size bytes, mapped at *map */
static int dmabuf_new(size_t size, void **map)
{
	struct udmabuf_create c = { 0 };
	int mfd, ud, fd;

	size = (size + 4095) & ~4095UL;
	mfd = memfd_create("vpubuf", MFD_ALLOW_SEALING);
	if (mfd < 0)
		die("memfd_create");
	if (ftruncate(mfd, size) || fcntl(mfd, F_ADD_SEALS, F_SEAL_SHRINK) < 0)
		die("memfd size/seal");
	*map = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, mfd, 0);
	if (*map == MAP_FAILED)
		die("mmap");
	ud = open("/dev/udmabuf", O_RDWR);
	if (ud < 0)
		die("/dev/udmabuf");
	c.memfd = mfd;
	c.size = size;
	fd = ioctl(ud, UDMABUF_CREATE, &c);
	if (fd < 0)
		die("UDMABUF_CREATE");
	close(ud);
	close(mfd);
	return fd;
}

static double now_ms(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

static int cmd_list(void)
{
	struct vpu_algo_info ai;

	for (ai.index = 0; ; ai.index++) {
		if (ioctl(vpu, VPU_IOC_ALGO_INFO, &ai) < 0) {
			if (errno == ENOENT)
				break;
			die("VPU_IOC_ALGO_INFO");
		}
		printf("%2u  %-32s  cores %s%s  %u bytes\n", ai.index, ai.name,
		       ai.cores & 1 ? "0" : "", ai.cores & 2 ? "1" : "", ai.length);
	}
	return 0;
}

struct ks {
	int fd;
	uint16_t *in, *out;
	unsigned int w, h;
	size_t plane;
};

static void ks_setup(struct ks *k, unsigned int w, unsigned int h)
{
	void *map;

	k->w = w;
	k->h = h;
	k->plane = ((size_t)w * h * 2 + 4095) & ~4095UL;
	k->fd = dmabuf_new(2 * k->plane, &map);
	k->in = map;
	k->out = (uint16_t *)((char *)map + k->plane);
}

static int ks_run(struct ks *k, unsigned int core, struct vpu_run *r)
{
	struct vpu_buffer_desc b[2];
	int32_t sett[2] = { (int32_t)k->w, (int32_t)k->h };
	int i;

	memset(b, 0, sizeof(b));
	for (i = 0; i < 2; i++) {
		b[i].port_id = i;		/* 0 i_U16_ImgG, 1 o_S16_ImgOut */
		b[i].format = 0;
		b[i].plane_count = 1;
		b[i].width = k->w;
		b[i].height = k->h;
		b[i].planes[0].fd = k->fd;
		b[i].planes[0].offset = i ? k->plane : 0;
		b[i].planes[0].stride = k->w * 2;
		b[i].planes[0].length = k->w * k->h * 2;
	}
	memset(r, 0, sizeof(*r));
	strcpy(r->algo, "vpu_flo_d2d_ksample");
	r->core = core;
	r->buffer_count = 2;
	r->buffers = (uintptr_t)b;
	r->sett = (uintptr_t)sett;
	r->sett_len = sizeof(sett);
	return ioctl(vpu, VPU_IOC_RUN, r);
}

static int cmd_ksample(unsigned int w, unsigned int h, unsigned int core)
{
	struct vpu_run r;
	struct ks k;
	unsigned int x, y, copied = 0, untouched = 0, bad = 0, rows = 0;
	double t0;

	ks_setup(&k, w, h);
	for (y = 0; y < h; y++)
		for (x = 0; x < w; x++) {
			k.in[y * w + x] = (uint16_t)(x + 3 * y + 7 * (y >> 4));
			k.out[y * w + x] = 0x5555;
		}
	t0 = now_ms();
	if (ks_run(&k, core, &r) < 0) {
		fprintf(stderr, "VPU_IOC_RUN: %s (state %02x)\n", strerror(errno), r.state);
		return 1;
	}
	printf("core %u, D2D %.3f ms, ioctl %.3f ms, state %02x%s\n", r.core_used,
	       r.duration_ns / 1e6, now_ms() - t0, r.state, r.loaded ? ", algorithm loaded" : "");
	for (y = 0; y < h; y++) {
		unsigned int row_copied = 0;

		for (x = 0; x < w; x++) {
			uint16_t o = k.out[y * w + x];

			if (o == k.in[y * w + x])
				copied++, row_copied++;
			else if (o == 0x5555)
				untouched++;
			else
				bad++;
		}
		if (row_copied == w)
			rows++;
	}
	printf("%ux%u: %u pixels copied (%u full rows), %u untouched, %u other\n",
	       w, h, copied, rows, untouched, bad);
	return bad ? 2 : 0;
}

static int cmd_bench(int n, unsigned int core)
{
	struct vpu_run r;
	struct ks k;
	double t0, d2d = 0;
	int i;

	ks_setup(&k, 64, 64);
	memset(k.in, 0x11, k.plane);
	t0 = now_ms();
	for (i = 0; i < n; i++) {
		if (ks_run(&k, core, &r) < 0) {
			fprintf(stderr, "run %d: %s\n", i, strerror(errno));
			return 1;
		}
		d2d += r.duration_ns / 1e6;
	}
	printf("%d runs: %.3f ms per ioctl, %.3f ms per D2D\n", n, (now_ms() - t0) / n, d2d / n);
	return 0;
}

static int cmd_log(unsigned int core)
{
	static char buf[0x8000];
	struct vpu_fw_log l = { .core = core, .size = sizeof(buf) - 1, .ptr = (uintptr_t)buf };

	if (ioctl(vpu, VPU_IOC_FW_LOG, &l) < 0)
		die("VPU_IOC_FW_LOG");
	buf[l.size] = 0;
	fputs(buf, stdout);
	if (l.size && buf[l.size - 1] != '\n')
		putchar('\n');
	return 0;
}

#define GUARD	(4u << 20)

static int cmd_run(int argc, char **argv)
{
	const char *algo = argv[2];
	unsigned int w = atoi(argv[3]), h = atoi(argv[4]), bpp = atoi(argv[5]);
	unsigned int fmt = strtoul(argv[6], NULL, 0), nbuf = atoi(argv[7]);
	unsigned int core = argc > 8 ? strtoul(argv[8], NULL, 0) : VPU_CORE_ANY;
	struct vpu_buffer_desc b[VPU_MAX_BUFFERS];
	int32_t sett[64];
	unsigned int nsett = 0, i;
	size_t len = (size_t)w * h * bpp, size = ((len + 4095) & ~4095UL) + GUARD;
	uint8_t *map[VPU_MAX_BUFFERS];
	struct vpu_run r;
	int fd[VPU_MAX_BUFFERS];

	if (!w || !h || !bpp || !nbuf || nbuf > VPU_MAX_BUFFERS) {
		fprintf(stderr, "bad arguments\n");
		return 1;
	}
	for (i = 9; i < (unsigned int)argc && nsett < 64; i++)
		sett[nsett++] = (int32_t)strtol(argv[i], NULL, 0);
	memset(b, 0, sizeof(b));
	for (i = 0; i < nbuf; i++) {
		void *m;
		size_t k;

		fd[i] = dmabuf_new(size, &m);
		map[i] = m;
		if (i == 0)
			for (k = 0; k < len; k++)
				map[i][k] = (uint8_t)((k % (w * bpp)) / bpp + (k / (w * bpp)));
		else
			memset(map[i], 0x55, size);
		if (i == 0 && getenv("VPUIN")) {
			FILE *f = fopen(getenv("VPUIN"), "rb");

			if (!f || fread(map[i], 1, len, f) != len)
				die("VPUIN");
			fclose(f);
		}
		if (i == 0)
			memset(map[i] + len, 0x55, size - len);
		b[i].port_id = i;
		b[i].format = fmt;
		b[i].plane_count = 1;
		b[i].width = w;
		b[i].height = h;
		b[i].planes[0].fd = fd[i];
		b[i].planes[0].stride = w * bpp;
		b[i].planes[0].length = len;
	}
	memset(&r, 0, sizeof(r));
	snprintf(r.algo, sizeof(r.algo), "%s", algo);
	r.core = core;
	r.buffer_count = nbuf;
	r.buffers = (uintptr_t)b;
	r.sett = (uintptr_t)sett;
	r.sett_len = nsett * 4;
	r.timeout_ms = 5000;
	if (ioctl(vpu, VPU_IOC_RUN, &r) < 0)
		printf("VPU_IOC_RUN: %s (state %02x)\n", strerror(errno), r.state);
	else
		printf("core %u, D2D %.3f ms, state %02x\n", r.core_used, r.duration_ns / 1e6, r.state);
	if (getenv("VPUDUMP"))
		for (i = 0; i < nbuf; i++) {
			char fn[256];
			FILE *f;

			snprintf(fn, sizeof(fn), "%s.%u", getenv("VPUDUMP"), i);
			f = fopen(fn, "wb");
			if (!f || fwrite(map[i], 1, len, f) != len)
				perror(fn);
			if (f)
				fclose(f);
		}
	for (i = 0; i < nbuf; i++) {
		size_t k, in = 0, beyond = 0, first = (size_t)-1, last = 0;

		for (k = 0; k < size; k++) {
			uint8_t want = (i == 0 && k < len && getenv("VPUIN")) ? map[i][k] :
				(i == 0 && k < len) ?
				(uint8_t)((k % (w * bpp)) / bpp + (k / (w * bpp))) : 0x55;

			if (map[i][k] == want)
				continue;
			if (k < len)
				in++;
			else
				beyond++;
			if (first == (size_t)-1)
				first = k;
			last = k;
		}
		printf("buffer %u: %zu bytes changed inside, %zu beyond the %zu-byte plane", i, in,
		       beyond, len);
		if (in || beyond)
			printf(" (offsets %zu..%zu)", first, last);
		printf("\n  head:");
		for (k = 0; k < 32 && k < size; k++)
			printf(" %02x", map[i][k]);
		printf("\n");
		if (h > 2) {
			printf("  row %u:", h / 2);
			for (k = 0; k < 32; k++)
				printf(" %02x", map[i][(size_t)(h / 2) * w * bpp + k]);
			printf("\n");
		}
	}
	return 0;
}

static unsigned int core_arg(int argc, char **argv, int i)
{
	return argc > i ? (unsigned int)strtoul(argv[i], NULL, 0) : VPU_CORE_ANY;
}

int main(int argc, char **argv)
{
	if (argc < 2) {
		fprintf(stderr, "usage: vpuctl list | ksample [W H [core]] | bench N [core] | log CORE |\n"
				"       run ALGO W H BPP FMT NBUF [CORE [SETT...]]\n");
		return 1;
	}
	vpu = open("/dev/vpu", O_RDWR);
	if (vpu < 0)
		die("/dev/vpu");
	if (!strcmp(argv[1], "list"))
		return cmd_list();
	if (!strcmp(argv[1], "ksample"))
		return cmd_ksample(argc > 3 ? atoi(argv[2]) : 64, argc > 3 ? atoi(argv[3]) : 64,
				   core_arg(argc, argv, 4));
	if (!strcmp(argv[1], "bench"))
		return cmd_bench(argc > 2 ? atoi(argv[2]) : 100, core_arg(argc, argv, 3));
	if (!strcmp(argv[1], "run") && argc >= 8)
		return cmd_run(argc, argv);
	if (!strcmp(argv[1], "log"))
		return cmd_log(argc > 2 ? atoi(argv[2]) : 0);
	fprintf(stderr, "unknown command %s\n", argv[1]);
	return 1;
}
