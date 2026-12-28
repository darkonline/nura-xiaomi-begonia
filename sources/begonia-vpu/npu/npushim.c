// SPDX-License-Identifier: GPL-2.0
/*
 * npushim - LD_PRELOAD library for the NeuroPilot chroot (bionic, aarch64).
 *
 * The stock libraries (libvpu.so, libion/libion_mtk) speak the stock kernel
 * ABI: /dev/vpu of the vpu 3.0 driver and the MediaTek ION_IOC_CUSTOM
 * commands. Our kernel has /dev/vpu of mt6785_vpu (its own ioctls 0x40..)
 * and begonia_ion (native ALLOC/FREE/SHARE/MAP/IMPORT; custom commands only
 * for 32-bit vpud). This library logs every ioctl on those two devices and
 * answers the stock ones in user space.
 *
 * NPUSHIM_MODE (default log):
 *  log  - stage B0, nothing reaches the VPU: ION GET_PHYS / MM_GET_IOVA return
 *         made-up addresses (0x80000000 + n MB), ENQUE_REQUEST is decoded,
 *         logged and fails with EIO;
 *  fake - as log, but ENQUE is accepted and DEQUE reports SUCCESS without
 *         running anything (NPUSHIM_FAKE=1 is the same);
 *  real - stage B1: the buffer address is a real mapping into the VPU
 *         (ION_IOC_SHARE + VPU_IOC_MAP on the shim's own /dev/vpu file, one per
 *         dma-buf, until the process exits) and ENQUE runs the request at once
 *         with VPU_IOC_RUN_RAW; DEQUE returns its result.
 *         Requests of a multi-core group (VPU_CORE_MULTIPROC, chained by
 *         next_req_id) are collected and run on both cores at the same time.
 * NPUSHIM_LOG=0: log errors only (default 1: every intercepted call).
 * LOAD_ALG_TO_POOL ("getAlgo") resolves the name with our VPU_IOC_ALGO_INFO
 * table in every mode; the stock id is our table index + 1.
 * Structures: stock vpu_drv.h (vpu 3.0) and ion/mtk/ion_drv.h, 64-bit; ours:
 * ../driver/mt6785_vpu_uapi.h.
 */
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

#include "../driver/mt6785_vpu_uapi.h"

/* ---- stock vpu 3.0 ABI ---- */
#define VPU_MAX_NUM_PORTS 32
#define VPU_MAX_NUM_CORES 3
#define VPU_MAX_NUM_PLANE 3
typedef uint8_t vpu_id_t;
struct vpu_prop_desc { vpu_id_t id; uint8_t type, access; uint32_t offset, count; char name[32]; };
struct vpu_port { vpu_id_t id; uint8_t usage, dir; char name[32]; };
struct vpu_algo {
	vpu_id_t id[VPU_MAX_NUM_CORES];
	uint8_t port_count, info_desc_count, sett_desc_count;
	uint32_t info_length, sett_length, bin_length;
	uint64_t info_ptr, bin_ptr;
	char name[32];
	struct vpu_prop_desc info_descs[32], sett_descs[32];
	struct vpu_port ports[VPU_MAX_NUM_PORTS];
};
struct vpu_power { uint8_t opp_step, freq_step; uint32_t bw; unsigned int core; uint8_t boost_value; };
struct vpu_plane { uint32_t stride, length; uint64_t ptr; };
struct vpu_buffer { vpu_id_t port_id; uint8_t format, plane_count; uint32_t width, height; struct vpu_plane planes[VPU_MAX_NUM_PLANE]; };
struct vpu_sett { uint32_t sett_lens; uint64_t sett_ptr, sett_ion_fd; };
struct vpu_request {
	unsigned long *user_id;
	uint64_t request_id;
	unsigned int requested_core, occupied_core;
	vpu_id_t algo_id[VPU_MAX_NUM_CORES];
	int frame_magic;
	uint8_t status, buffer_count;
	struct vpu_sett sett;
	uint64_t priv;
	struct vpu_buffer buffers[VPU_MAX_NUM_PORTS];
	uint64_t buf_ion_infos[VPU_MAX_NUM_PORTS * VPU_MAX_NUM_PLANE];
	struct vpu_power power_param;
	uint64_t busy_time;
	uint32_t bandwidth;
	uint8_t priority;
	uint64_t next_req_id;
};
struct vpu_status { int vpu_core_index; _Bool vpu_core_available; int pool_list_size; };


/* ---- MTK ION ---- */
struct ion_allocation_data64 { uint64_t len, align; uint32_t heap_id_mask, flags; int32_t handle; };
struct ion_fd_data { int32_t handle, fd; };
struct ion_custom_data64 { uint32_t cmd; uint64_t arg; };

#define NR(c) ((c) & 0xff)
#define TYPE(c) (((c) >> 8) & 0xff)
#define SIZE(c) (((c) >> 16) & 0x3fff)

static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static dev_t vpu_rdev, ion_rdev;
static int inited, fake, real, vfd = -1;

static int verbose = 1;	/* NPUSHIM_LOG=0: errors only */

static void vlg(const char *fmt, va_list ap)
{
	char b[512];
	int n = snprintf(b, sizeof(b), "npushim: ");

	n += vsnprintf(b + n, sizeof(b) - n, fmt, ap);
	if (n > (int)sizeof(b) - 2)
		n = sizeof(b) - 2;
	b[n++] = '\n';
	write(2, b, n);
}

/* trace: every intercepted call */
static void lg(const char *fmt, ...)
{
	va_list ap;

	if (!verbose)
		return;
	va_start(ap, fmt);
	vlg(fmt, ap);
	va_end(ap);
}

/* errors: always */
static void lge(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	vlg(fmt, ap);
	va_end(ap);
}

static long kioctl(int fd, unsigned long req, void *arg)
{
	return syscall(__NR_ioctl, fd, req, arg);
}

static void init(void)
{
	struct stat st;

	if (inited)
		return;
	inited = 1;
	if (!stat("/dev/vpu", &st))
		vpu_rdev = st.st_rdev;
	if (!stat("/dev/ion", &st))
		ion_rdev = st.st_rdev;
	{
		const char *m = getenv("NPUSHIM_MODE");

		if (getenv("NPUSHIM_LOG"))
			verbose = atoi(getenv("NPUSHIM_LOG"));

		fake = (m && !strcmp(m, "fake")) || (getenv("NPUSHIM_FAKE") && atoi(getenv("NPUSHIM_FAKE")));
		real = m && !strcmp(m, "real");
	}
	if (real) {
		vfd = open("/dev/vpu", O_RDWR | O_CLOEXEC);
		if (vfd < 0) {
			lge("real mode: open /dev/vpu: %s - falling back to log mode", strerror(errno));
			real = 0;
		}
	}
	lg("loaded: sizeof vpu_request %zu, vpu_algo %zu, vpu_buffer %zu; mode %s",
	   sizeof(struct vpu_request), sizeof(struct vpu_algo), sizeof(struct vpu_buffer),
	   real ? "real" : fake ? "fake" : "log");
}

/* ---------------- ION ---------------- */
#define NH 4096
static uint64_t h_len[NH], h_iova[NH];
static uint64_t next_iova = 0x80000000ull;

static uint64_t fake_iova(int h)
{
	if (h <= 0 || h >= NH)
		return 0;
	if (!h_iova[h]) {
		h_iova[h] = next_iova;
		next_iova += (h_len[h] + 0xfffff) & ~0xfffffull;
		if (!h_len[h])
			next_iova += 0x100000;
	}
	return h_iova[h];
}

/* real mode: the VPU address of the buffer behind an ION handle */
#define NM 1024
static struct { dev_t dev; ino_t ino; uint32_t iova; uint64_t size; } maps[NM];
static int nmaps;

static uint64_t real_iova(int ionfd, int h, uint64_t *size)
{
	struct ion_fd_data sd = { .handle = h, .fd = -1 };
	struct vpu_map m = { 0 };
	struct stat st;
	uint64_t iova = 0;

	*size = 0;
	if (kioctl(ionfd, 0xc0084904u /* ION_IOC_SHARE */, &sd) || sd.fd < 0) {
		lge("real: SHARE handle %d: %s", h, strerror(errno));
		return 0;
	}
	if (fstat(sd.fd, &st))
		goto out;
	for (int i = 0; i < nmaps; i++)
		if (maps[i].dev == st.st_dev && maps[i].ino == st.st_ino) {
			iova = maps[i].iova;
			*size = maps[i].size;
			goto out;
		}
	m.fd = sd.fd;
	if (kioctl(vfd, VPU_IOC_MAP, &m)) {
		lge("real: VPU_IOC_MAP handle %d: %s", h, strerror(errno));
		goto out;
	}
	iova = m.iova;
	*size = m.size;
	if (nmaps < NM) {
		maps[nmaps].dev = st.st_dev;
		maps[nmaps].ino = st.st_ino;
		maps[nmaps].iova = m.iova;
		maps[nmaps].size = m.size;
		nmaps++;
	}
	lg("real: mapped handle %d (inode %lu) at 0x%x, %llu bytes", h, (unsigned long)st.st_ino,
	   m.iova, (unsigned long long)m.size);
out:
	close(sd.fd);
	return iova;
}

static int ion_custom(int fd, struct ion_custom_data64 *cd)
{
	uint8_t *p = (uint8_t *)(uintptr_t)cd->arg;
	int sub = *(int *)p, h = *(int *)(p + 8);

	if (cd->cmd == 0) {		/* ION_CMD_SYSTEM */
		switch (sub) {
		case 1:			/* GET_PHYS */
			if (real) {
				uint64_t sz;

				*(uint64_t *)(p + 16) = real_iova(fd, h, &sz);
				*(uint64_t *)(p + 24) = sz;
				if (!*(uint64_t *)(p + 16)) {
					errno = EFAULT;
					return -1;
				}
				return 0;
			}
			*(uint64_t *)(p + 16) = fake_iova(h);
			*(uint64_t *)(p + 24) = h > 0 && h < NH ? h_len[h] : 0;
			lg("ion sys GET_PHYS h %d -> 0x%llx len %llu", h,
			   (unsigned long long)*(uint64_t *)(p + 16), (unsigned long long)*(uint64_t *)(p + 24));
			return 0;
		case 4:			/* SET_CLIENT_NAME */
			lg("ion sys SET_CLIENT_NAME '%.48s'", (char *)(p + 8));
			return 0;
		case 2:			/* GET_CLIENT */
			*(uint32_t *)(p + 8) = 0;
			return 0;
		case 0:			/* CACHE_SYNC */
			lg("ion sys CACHE_SYNC h %d type %u size %u", h, *(uint32_t *)(p + 28), *(uint32_t *)(p + 24));
			return 0;
		default:
			lg("ion sys cmd %d (ignored)", sub);
			return 0;
		}
	}
	if (cd->cmd == 1) {		/* ION_CMD_MULTIMEDIA */
		int module = *(int *)(p + 16);

		switch (sub) {
		case 0: case 5:		/* CONFIG_BUFFER(_EXT) */
			lg("ion mm CONFIG_BUFFER%s h %d module %d security %u coherent %u",
			   sub == 5 ? "_EXT" : "", h, module, *(uint32_t *)(p + 20), *(uint32_t *)(p + 24));
			return 0;
		case 8: case 9:		/* GET_IOVA(_EXT) */
			if (real) {
				uint64_t sz;

				*(uint64_t *)(p + 40) = real_iova(fd, h, &sz);
				*(uint64_t *)(p + 48) = sz;
				lg("ion mm GET_IOVA h %d module %d -> 0x%llx", h, module,
				   (unsigned long long)*(uint64_t *)(p + 40));
				if (!*(uint64_t *)(p + 40)) {
					errno = EFAULT;
					return -1;
				}
				return 0;
			}
			*(uint64_t *)(p + 40) = fake_iova(h);
			*(uint64_t *)(p + 48) = h > 0 && h < NH ? h_len[h] : 0;
			lg("ion mm GET_IOVA%s h %d module %d -> 0x%llx len %llu", sub == 9 ? "_EXT" : "", h, module,
			   (unsigned long long)*(uint64_t *)(p + 40), (unsigned long long)*(uint64_t *)(p + 48));
			return 0;
		default:
			lg("ion mm cmd %d h %d (ignored)", sub, h);
			return 0;
		}
	}
	lge("ion custom cmd %u (refused)", cd->cmd);
	errno = ENOTTY;
	return -1;
}

static int ion_ioctl(int fd, unsigned int req, void *arg)
{
	long r;

	if (TYPE(req) == 'I' && NR(req) == 6 && SIZE(req) == sizeof(struct ion_custom_data64))
		return ion_custom(fd, arg);
	r = kioctl(fd, req, arg);
	if (TYPE(req) == 'I' && NR(req) == 0 && SIZE(req) == sizeof(struct ion_allocation_data64)) {
		struct ion_allocation_data64 *a = arg;

		lg("ion ALLOC len %llu align %llu heaps 0x%x flags 0x%x -> %ld handle %d",
		   (unsigned long long)a->len, (unsigned long long)a->align, a->heap_id_mask, a->flags, r, a->handle);
		if (!r && a->handle > 0 && a->handle < NH) {
			h_len[a->handle] = a->len;
			h_iova[a->handle] = 0;
		}
	} else if (TYPE(req) == 'I' && NR(req) == 5) {	/* IMPORT */
		struct ion_fd_data *d = arg;

		if (!r && d->handle > 0 && d->handle < NH) {
			off_t sz = lseek(d->fd, 0, SEEK_END);

			if (sz > 0 && (uint64_t)sz != h_len[d->handle]) {
				h_len[d->handle] = sz;
				h_iova[d->handle] = 0;
			}
		}
		lg("ion IMPORT fd %d -> %ld handle %d len %llu", d->fd, r, d->handle,
		   (unsigned long long)(d->handle > 0 && d->handle < NH ? h_len[d->handle] : 0));
	} else if (TYPE(req) == 'I' && NR(req) == 1) {
		int h = *(int *)arg;

		lg("ion FREE handle %d -> %ld", h, r);
		if (!r && h > 0 && h < NH)
			h_len[h] = h_iova[h] = 0;
	} else if (TYPE(req) == 'I' && (NR(req) == 2 || NR(req) == 4)) {
		struct ion_fd_data *d = arg;

		lg("ion %s handle %d -> %ld fd %d", NR(req) == 2 ? "MAP" : "SHARE", d->handle, r, d->fd);
	} else {
		lg("ion ioctl 0x%x -> %ld", req, r);
	}
	return r;
}

/* ---------------- VPU ---------------- */
#define NA 64
static struct vpu_algo_info tab[NA];
static int ntab = -1;

static void load_tab(int fd)
{
	if (ntab >= 0)
		return;
	for (ntab = 0; ntab < NA; ntab++) {
		tab[ntab].index = ntab;
		if (kioctl(fd, VPU_IOC_ALGO_INFO, &tab[ntab]))
			break;
	}
	lg("our algorithm table: %d entries", ntab);
}

static struct { uint64_t id; uint8_t status; unsigned int core; uint64_t busy; } pending[16];
static int npending;

/*
 * real mode: run the request now (VPU_IOC_RUN_RAW) on core force (0/1) or,
 * if force < 0, on the requested one; <0: refused, else stock status
 */
static int run_real(const struct vpu_request *q, int force, unsigned int *core, uint64_t *busy)
{
	struct vpu_run_raw r;
	unsigned int req = force >= 0 ? (unsigned int)force : q->requested_core & 0xffff;
	int id = q->algo_id[0] ? q->algo_id[0] : q->algo_id[1];

	if (id < 1 || id > ntab) {
		lge("real: unknown algo id %d", id);
		errno = EINVAL;
		return -1;
	}
	memset(&r, 0, sizeof(r));
	memcpy(r.algo, tab[id - 1].name, sizeof(r.algo));
	r.core = req < 2 ? req : VPU_CORE_ANY;
	r.buffer_count = q->buffer_count;
	r.buffers = (uintptr_t)q->buffers;	/* stock struct vpu_buffer = vpu_raw_buffer */
	r.sett_iova = (uint32_t)q->sett.sett_ptr;
	r.sett_len = q->sett.sett_lens;
	if (kioctl(vfd, VPU_IOC_RUN_RAW, &r)) {
		int e = errno;

		lge("real: RUN_RAW %s: %s (state 0x%x)", r.algo, strerror(e), r.state);
		if (e == EINVAL || e == ENOENT || e == EFAULT) {
			errno = e;
			return -1;
		}
		*core = r.core_used;
		*busy = r.duration_ns;
		return e == ETIMEDOUT ? 2 : 5;	/* VPU_REQ_STATUS_TIMEOUT / FAILURE */
	}
	lg("real: RUN_RAW %s on core %u: %llu us%s, state 0x%x", r.algo, r.core_used,
	   (unsigned long long)(r.duration_ns / 1000), r.loaded ? " (loaded)" : "", r.state);
	*core = r.core_used;
	*busy = r.duration_ns;
	return 0;
}

/*
 * Stock multi-core requests (requested_core | VPU_CORE_MULTIPROC): the library
 * enqueues a chain linked by next_req_id (0 = last). The stock driver keeps the
 * chain until its last request arrives and then lets both core threads take
 * its requests: they run at the same time and the firmware halves sync with
 * each other through memory (one alone waits forever). Here: collect the
 * chain, then run request 2k on core 0 in a helper thread and 2k+1 on core 1
 * in this one.
 */
#define VPU_CORE_MULTIPROC 0x10000
#define NG 8
static struct vpu_request *grp[NG];
static int ngrp;

struct grp_job { struct vpu_request *q; int core, st; unsigned int used; uint64_t busy; };

static void *grp_thread(void *arg)
{
	struct grp_job *j = arg;

	j->st = run_real(j->q, j->core, &j->used, &j->busy);
	return NULL;
}

static void grp_done(struct grp_job *j)
{
	if (npending >= 16)
		return;
	pending[npending].id = j->q->request_id;
	pending[npending].status = j->st < 0 ? 5 : j->st;
	pending[npending].core = j->used;
	pending[npending].busy = j->busy;
	npending++;
}

static void run_group(void)
{
	for (int b = 0; b < ngrp; b += 2) {
		struct grp_job j0 = { grp[b], 0, 5, 0, 0 }, j1 = { NULL, 1, 5, 1, 0 };
		pthread_t t;

		if (b + 1 >= ngrp) {
			j0.core = -1;	/* odd one out: any core */
			grp_thread(&j0);
			grp_done(&j0);
			continue;
		}
		j1.q = grp[b + 1];
		if (pthread_create(&t, NULL, grp_thread, &j0)) {
			lge("group: pthread_create failed, running one after the other");
			grp_thread(&j0);
			grp_thread(&j1);
		} else {
			grp_thread(&j1);
			pthread_join(t, NULL);
		}
		lg("group: requests %d/%d of %d: status %d/%d", b, b + 1, ngrp, j0.st, j1.st);
		grp_done(&j0);
		grp_done(&j1);
	}
	ngrp = 0;
}

static void dump_request(const struct vpu_request *q)
{
	lg("ENQUE id 0x%llx core 0x%x algo %u/%u/%u magic %d status %u buffers %u sett len %u ptr 0x%llx fd %lld prio %u boost %u next 0x%llx",
	   (unsigned long long)q->request_id, q->requested_core, q->algo_id[0], q->algo_id[1], q->algo_id[2],
	   q->frame_magic, q->status, q->buffer_count, q->sett.sett_lens, (unsigned long long)q->sett.sett_ptr,
	   (long long)q->sett.sett_ion_fd, q->priority, q->power_param.boost_value, (unsigned long long)q->next_req_id);
	for (int i = 0; i < q->buffer_count && i < VPU_MAX_NUM_PORTS; i++) {
		const struct vpu_buffer *b = &q->buffers[i];

		lg("  buf %d port %u fmt %u %ux%u planes %u: [0x%llx len %u stride %u] [0x%llx len %u] ion[%d]=%lld",
		   i, b->port_id, b->format, b->width, b->height, b->plane_count,
		   (unsigned long long)b->planes[0].ptr, b->planes[0].length, b->planes[0].stride,
		   (unsigned long long)b->planes[1].ptr, b->planes[1].length,
		   i, (long long)q->buf_ion_infos[i]);
	}
}

static int vpu_ioctl(int fd, unsigned int req, void *arg)
{
	if (TYPE(req) != 'v' || (NR(req) >= 0x40 && NR(req) < 0x50))
		return kioctl(fd, req, arg);	/* our own ABI: pass through */

	switch (NR(req)) {
	case 0: {
		struct vpu_power *pw = arg;

		lg("SET_POWER opp %u freq %u bw %u core %u boost %u", pw->opp_step, pw->freq_step, pw->bw, pw->core, pw->boost_value);
		return 0;
	}
	case 1: {
		struct vpu_request *q = arg;

		unsigned int core = 0;
		uint64_t busy = 1000;
		int st = 0;

		dump_request(q);
		if (real && (q->requested_core & VPU_CORE_MULTIPROC)) {
			load_tab(fd);
			if (ngrp >= NG) {
				errno = EBUSY;
				return -1;
			}
			grp[ngrp++] = q;	/* the library keeps it until DEQUE */
			if (!q->next_req_id)
				run_group();
			return 0;
		}
		if (real) {
			load_tab(fd);
			st = run_real(q, -1, &core, &busy);
			if (st < 0)
				return -1;
		} else if (!fake) {
			errno = EIO;
			return -1;
		}
		if (npending >= 16) {
			errno = EBUSY;
			return -1;
		}
		pending[npending].id = q->request_id;
		pending[npending].status = st;
		pending[npending].core = core;
		pending[npending].busy = busy;
		npending++;
		return 0;
	}
	case 2: {
		struct vpu_request *q = arg;

		lg("DEQUE id 0x%llx (%d pending)", (unsigned long long)q->request_id, npending);
		for (int i = 0; i < npending; i++)
			if (pending[i].id == q->request_id) {
				q->status = pending[i].status;
				q->occupied_core = pending[i].core;
				q->busy_time = pending[i].busy;
				q->bandwidth = 0;
				pending[i] = pending[--npending];
				return 0;
			}
		errno = EINVAL;
		return -1;
	}
	case 7: {			/* LOAD_ALG_TO_POOL: getAlgo */
		struct vpu_algo *a = arg;
		int found = 0;

		load_tab(fd);
		memset(a->id, 0, sizeof(a->id));
		for (int i = 0; i < ntab; i++)
			if (!strncmp(tab[i].name, a->name, 32))
				for (int c = 0; c < 2; c++)
					if ((tab[i].cores & (1u << c)) && !a->id[c]) {
						a->id[c] = i + 1;
						found = 1;
					}
		lg("LOAD_ALG_TO_POOL '%.32s' -> %s ids %u/%u", a->name, found ? "found" : "not found", a->id[0], a->id[1]);
		if (!found) {
			errno = ESPIPE;
			return -1;
		}
		return 0;
	}
	case 10: {
		struct vpu_status *s = arg;

		lg("GET_CORE_STATUS core %d", s->vpu_core_index);
		s->vpu_core_available = 1;
		s->pool_list_size = 0;
		return 0;
	}
	case 11:
		lg("OPEN_DEV_NOTICE fd %d caller '%.32s'", *(int *)arg, (char *)arg + 4);
		return 0;
	case 12:
		lg("CLOSE_DEV_NOTICE fd %d", *(int *)arg);
		return 0;
	case 3: case 4: case 5: case 6: case 13: case 14: case 15: case 16: case 60: case 61:
		lg("vpu ioctl nr %u (accepted, nothing done)", NR(req));
		return 0;
	default:
		lge("vpu ioctl nr %u size %u (refused)", NR(req), SIZE(req));
		errno = ENOTTY;
		return -1;
	}
}

int ioctl(int fd, int request, ...)
{
	va_list ap;
	void *arg;
	struct stat st;
	unsigned int req = (unsigned int)request;
	int r;

	va_start(ap, request);
	arg = va_arg(ap, void *);
	va_end(ap);
	if ((TYPE(req) != 'v' && TYPE(req) != 'I') || fstat(fd, &st) || !S_ISCHR(st.st_mode))
		return kioctl(fd, req, arg);
	pthread_mutex_lock(&mu);
	init();
	if (vpu_rdev && st.st_rdev == vpu_rdev)
		r = vpu_ioctl(fd, req, arg);
	else if (ion_rdev && st.st_rdev == ion_rdev)
		r = ion_ioctl(fd, req, arg);
	else
		r = kioctl(fd, req, arg);
	pthread_mutex_unlock(&mu);
	return r;
}
