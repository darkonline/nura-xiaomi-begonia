// SPDX-License-Identifier: GPL-2.0
/*
 * tflite_serve - keep a .tflite model loaded with the stock MediaTek TFLite
 * (libtflite_mtk.so) in the bionic chroot and run it for clients over a
 * Unix socket: the bridge between Linux programs and the VPU (programs
 * of the Linux system cannot load the Android libraries themselves).
 *
 *   tflite_serve [-t IDLE_SECONDS] [-g GID] [-s SOCKET] MODEL
 *
 * Two interpreters of MODEL: on the Neuron delegate (VPU, quant8) and on
 * the TFLite CPU kernels, to compare. The socket comes from systemd
 * (LISTEN_FDS: fd 3, socket activation) or is created at SOCKET (default
 * npu.sock in the current directory) with mode 0660 and group GID.
 * After IDLE_SECONDS (default 60) without a client the server exits;
 * systemd starts it again on the next connection.
 *
 * Protocol (little endian, one request at a time per connection; a client
 * may keep the connection for many requests):
 *   info request:  u32 magic 'NPU1', u32 op 0, u32 0
 *   info reply:    u32 status 0, u32 in_bytes, u32 out_bytes
 *   run request:   u32 magic, u32 op 1 (VPU) or 2 (CPU), u32 len, len bytes
 *   run reply:     u32 status, f32 milliseconds, u32 out_len, out_len bytes
 * status: 0 ok, 1 bad request, 2 the interpreter failed.
 *
 * Build: NDK clang --target=aarch64-linux-android30
 */
#include <dlfcn.h>
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

typedef struct TFL TFL;
typedef struct TFLOpt TFLOpt;
enum { IN = 0, OUT = 1 };				/* TFLiteBufferType */
enum { ACC_CPU = 0, ACC_NNAPI = 1, ACC_NEURON = 2 };	/* AccelerationMode */
#define MAGIC 0x3155504eu				/* "NPU1" */

static int (*ANeuroPilotTFLiteOptions_create)(TFLOpt **);
static int (*ANeuroPilotTFLiteOptions_setAccelerationMode)(TFLOpt *, int);
static int (*ANeuroPilotTFLite_createAdv)(TFL **, const char *, TFLOpt *);
static int (*ANeuroPilotTFLite_getTensorCount)(TFL *, int, int32_t *);
static int (*ANeuroPilotTFLite_getTensorByteSize)(TFL *, int, int, size_t *);
static int (*ANeuroPilotTFLite_setInputTensorData)(TFL *, int, const void *, size_t);
static int (*ANeuroPilotTFLite_getOutputTensorData)(TFL *, int, void *, size_t);
static int (*ANeuroPilotTFLite_invoke)(TFL *);

static TFL *tfl[2];			/* 0: VPU, 1: CPU */
static size_t in_bytes, out_bytes;

static double now_ms(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

static TFL *create(const char *model, int mode)
{
	TFLOpt *o = NULL;
	TFL *t = NULL;
	int r = ANeuroPilotTFLiteOptions_create(&o);

	if (!r)
		r = ANeuroPilotTFLiteOptions_setAccelerationMode(o, mode);
	if (!r)
		r = ANeuroPilotTFLite_createAdv(&t, model, o);
	if (r || !t) {
		fprintf(stderr, "tflite_serve: create (%s): %d\n", mode == ACC_CPU ? "cpu" : "neuron", r);
		return NULL;
	}
	return t;
}

static int full_read(int fd, void *buf, size_t n)
{
	char *p = buf;

	while (n) {
		ssize_t r = read(fd, p, n);

		if (r < 0 && errno == EINTR)
			continue;
		if (r <= 0)
			return -1;
		p += r;
		n -= r;
	}
	return 0;
}

static int full_write(int fd, const void *buf, size_t n)
{
	const char *p = buf;

	while (n) {
		ssize_t r = write(fd, p, n);

		if (r < 0 && errno == EINTR)
			continue;
		if (r <= 0)
			return -1;
		p += r;
		n -= r;
	}
	return 0;
}

/* one client, until it closes the connection */
static void serve(int c, void *in, void *out)
{
	for (;;) {
		uint32_t h[3], rep[3];

		if (full_read(c, h, sizeof(h)) || h[0] != MAGIC)
			return;
		if (h[1] == 0) {
			rep[0] = 0;
			rep[1] = in_bytes;
			rep[2] = out_bytes;
			if (full_write(c, rep, sizeof(rep)))
				return;
			continue;
		}
		if ((h[1] != 1 && h[1] != 2) || h[2] != in_bytes) {
			rep[0] = 1;
			rep[1] = 0;
			rep[2] = 0;
			full_write(c, rep, sizeof(rep));
			return;
		}
		if (full_read(c, in, in_bytes))
			return;
		TFL *t = tfl[h[1] - 1];
		float ms = 0;
		int r = !t || ANeuroPilotTFLite_setInputTensorData(t, 0, in, in_bytes);
		if (!r) {
			double t0 = now_ms();

			r = ANeuroPilotTFLite_invoke(t);
			ms = now_ms() - t0;
		}
		if (!r)
			r = ANeuroPilotTFLite_getOutputTensorData(t, 0, out, out_bytes);
		rep[0] = r ? 2 : 0;
		memcpy(&rep[1], &ms, sizeof(ms));
		rep[2] = r ? 0 : out_bytes;
		if (full_write(c, rep, sizeof(rep)) || (!r && full_write(c, out, out_bytes)))
			return;
	}
}

int main(int argc, char **argv)
{
	int idle = 60, gid = -1, opt, s = -1;
	const char *path = "npu.sock";

	if (getenv("NPU_SHIM") && !getenv("LD_PRELOAD")) {
		setenv("LD_PRELOAD", getenv("NPU_SHIM"), 1);
		execv("/proc/self/exe", argv);
		perror("execv");
	}
	setvbuf(stdout, NULL, _IONBF, 0);
	signal(SIGPIPE, SIG_IGN);
	if (getenv("NPU_CWD") && chdir(getenv("NPU_CWD")))
		perror("chdir");
	while ((opt = getopt(argc, argv, "t:g:s:")) != -1) {
		if (opt == 't')
			idle = atoi(optarg);
		else if (opt == 'g')
			gid = atoi(optarg);
		else if (opt == 's')
			path = optarg;
	}
	if (optind >= argc) {
		fprintf(stderr, "usage: tflite_serve [-t IDLE_SECONDS] [-g GID] [-s SOCKET] MODEL\n");
		return 2;
	}
	/* see tflite_run.c: the adapter first, or libarmnn throws std::bad_cast */
	if (!dlopen("libneuron_adapter.so", RTLD_NOW | RTLD_GLOBAL))
		fprintf(stderr, "dlopen libneuron_adapter.so: %s\n", dlerror());
	void *lib = dlopen("libtflite_mtk.so", RTLD_NOW);
	if (!lib) {
		fprintf(stderr, "dlopen: %s\n", dlerror());
		return 1;
	}
#define L(n) do { *(void **)&n = dlsym(lib, #n); if (!n) { fprintf(stderr, "no symbol %s\n", #n); return 1; } } while (0)
	L(ANeuroPilotTFLiteOptions_create); L(ANeuroPilotTFLiteOptions_setAccelerationMode);
	L(ANeuroPilotTFLite_createAdv); L(ANeuroPilotTFLite_getTensorCount);
	L(ANeuroPilotTFLite_getTensorByteSize); L(ANeuroPilotTFLite_setInputTensorData);
	L(ANeuroPilotTFLite_getOutputTensorData); L(ANeuroPilotTFLite_invoke);
#undef L
	double t0 = now_ms();
	tfl[0] = create(argv[optind], ACC_NEURON);
	tfl[1] = create(argv[optind], ACC_CPU);
	TFL *t = tfl[0] ? tfl[0] : tfl[1];
	if (!t)
		return 1;
	int32_t nin = 0, nout = 0;
	ANeuroPilotTFLite_getTensorCount(t, IN, &nin);
	ANeuroPilotTFLite_getTensorCount(t, OUT, &nout);
	if (nin != 1 || nout < 1) {
		fprintf(stderr, "tflite_serve: the model has %d inputs, %d outputs (need 1 and 1+)\n", nin, nout);
		return 1;
	}
	ANeuroPilotTFLite_getTensorByteSize(t, IN, 0, &in_bytes);
	ANeuroPilotTFLite_getTensorByteSize(t, OUT, 0, &out_bytes);
	void *in = calloc(1, in_bytes), *out = calloc(1, out_bytes);
	/* the first run of the delegate compiles the model for the VPU: do it now */
	for (int i = 0; i < 2; i++)
		if (tfl[i] && (ANeuroPilotTFLite_setInputTensorData(tfl[i], 0, in, in_bytes) || ANeuroPilotTFLite_invoke(tfl[i]))) {
			fprintf(stderr, "tflite_serve: the %s interpreter does not run\n", i ? "CPU" : "VPU");
			tfl[i] = NULL;
		}
	printf("tflite_serve: %s, input %zu bytes, output %zu bytes, VPU %s, CPU %s, ready in %.0f ms\n",
	       argv[optind], in_bytes, out_bytes, tfl[0] ? "yes" : "no", tfl[1] ? "yes" : "no", now_ms() - t0);

	const char *lfds = getenv("LISTEN_FDS");
	if (lfds && atoi(lfds) >= 1) {
		s = 3;
	} else {
		struct sockaddr_un a = { .sun_family = AF_UNIX };

		snprintf(a.sun_path, sizeof(a.sun_path), "%s", path);
		unlink(path);
		s = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
		if (s < 0 || bind(s, (struct sockaddr *)&a, sizeof(a)) || listen(s, 4)) {
			perror("tflite_serve: socket");
			return 1;
		}
		chmod(path, 0660);
		if (gid >= 0 && chown(path, 0, gid))
			perror("tflite_serve: chown");
	}
	for (;;) {
		struct pollfd p = { .fd = s, .events = POLLIN };
		int r = poll(&p, 1, idle > 0 ? idle * 1000 : -1);

		if (r < 0 && errno == EINTR)
			continue;
		if (r <= 0)
			break;			/* idle: systemd starts us again */
		int c = accept4(s, NULL, NULL, SOCK_CLOEXEC);
		if (c < 0)
			continue;
		serve(c, in, out);
		close(c);
	}
	printf("tflite_serve: idle for %d s, exiting\n", idle);
	return 0;
}
