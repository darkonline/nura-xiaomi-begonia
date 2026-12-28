// SPDX-License-Identifier: GPL-2.0
/*
 * tflite_run - run a .tflite model with the stock MediaTek TFLite
 * (libtflite_mtk.so, "NeuroPilot TFLite shim") in the bionic chroot.
 *
 *   tflite_run [-m cpu|neuron|nnapi] [-n RUNS] [-o PREFIX] MODEL INPUT...
 *
 * -m: where TFLite runs the model: cpu (its own kernels), neuron (the Neuron
 *     delegate: libneuron_adapter -> VPU for quant8; default), nnapi (Android
 *     NNAPI, not in the chroot). INPUT: raw tensor data, one file per model
 *     input. Prints the first run and the average of the others, and the CPU
 *     time the process used per run (about how many cores TFLite kept busy);
 *     writes every output to PREFIX.<n> (default out).
 *
 * The shim API (exported by libtflite_mtk.so) is looked up with dlsym.
 * Build: NDK clang --target=aarch64-linux-android30
 */
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>
#include <unistd.h>

typedef struct TFL TFL;
typedef struct TFLOpt TFLOpt;
enum { IN = 0, OUT = 1 };				/* TFLiteBufferType */
enum { ACC_CPU = 0, ACC_NNAPI = 1, ACC_NEURON = 2 };	/* AccelerationMode */

static int (*ANeuroPilotTFLiteOptions_create)(TFLOpt **);
static int (*ANeuroPilotTFLiteOptions_setAccelerationMode)(TFLOpt *, int);
static void (*ANeuroPilotTFLiteOptions_free)(TFLOpt *);
static int (*ANeuroPilotTFLite_createAdv)(TFL **, const char *, TFLOpt *);
static int (*ANeuroPilotTFLite_getTensorCount)(TFL *, int, int32_t *);
static int (*ANeuroPilotTFLite_getTensorByteSize)(TFL *, int, int, size_t *);
static int (*ANeuroPilotTFLite_setInputTensorData)(TFL *, int, const void *, size_t);
static int (*ANeuroPilotTFLite_getOutputTensorData)(TFL *, int, void *, size_t);
static int (*ANeuroPilotTFLite_invoke)(TFL *);
static void (*ANeuroPilotTFLite_free)(TFL *);

static double now_ms(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

static double cpu_ms(void)
{
	struct rusage r;

	getrusage(RUSAGE_SELF, &r);
	return (r.ru_utime.tv_sec + r.ru_stime.tv_sec) * 1e3 + (r.ru_utime.tv_usec + r.ru_stime.tv_usec) / 1e3;
}

int main(int argc, char **argv)
{
	int mode = ACC_NEURON, runs = 20, opt;
	const char *prefix = "out", *mname = "neuron";

	if (getenv("NPU_SHIM") && !getenv("LD_PRELOAD")) {
		setenv("LD_PRELOAD", getenv("NPU_SHIM"), 1);
		execv("/proc/self/exe", argv);
		perror("execv");
	}
	setvbuf(stdout, NULL, _IONBF, 0);
	/* begonia-npu binds the caller's directory to /work: relative names */
	if (getenv("NPU_CWD") && chdir(getenv("NPU_CWD")))
		perror("chdir");
	while ((opt = getopt(argc, argv, "m:n:o:")) != -1) {
		if (opt == 'm') {
			mname = optarg;
			mode = !strcmp(optarg, "cpu") ? ACC_CPU : !strcmp(optarg, "nnapi") ? ACC_NNAPI : ACC_NEURON;
		} else if (opt == 'n') {
			runs = atoi(optarg) > 1 ? atoi(optarg) : 2;
		} else if (opt == 'o') {
			prefix = optarg;
		}
	}
	if (optind + 1 >= argc) {
		fprintf(stderr, "usage: tflite_run [-m cpu|neuron|nnapi] [-n RUNS] [-o PREFIX] MODEL INPUT...\n");
		return 2;
	}
	/*
	 * The Neuron delegate dlopens libneuron_adapter.so itself; its dependency
	 * libarmnn.so then throws std::bad_cast in a static constructor
	 * (arm_compute::get_cpu_configuration -> locale::use_facet): the
	 * locale of the libc++ that libtflite_mtk.so carries statically gets
	 * mixed with the shared one. Loaded here first, as neuron_bench does,
	 * the adapter initializes cleanly and the delegate gets this handle.
	 * (libneuronusdk_adapter.mtk.so, tried before it, needs the APUWare HIDL
	 * service and is left out of the chroot.)
	 */
	if (mode == ACC_NEURON && !dlopen("libneuron_adapter.so", RTLD_NOW | RTLD_GLOBAL))
		printf("dlopen libneuron_adapter.so: %s\n", dlerror());
	void *lib = dlopen("libtflite_mtk.so", RTLD_NOW);
	if (!lib) {
		printf("dlopen: %s\n", dlerror());
		return 1;
	}
#define L(n) do { *(void **)&n = dlsym(lib, #n); if (!n) { printf("no symbol %s\n", #n); return 1; } } while (0)
	L(ANeuroPilotTFLiteOptions_create); L(ANeuroPilotTFLiteOptions_setAccelerationMode);
	L(ANeuroPilotTFLiteOptions_free); L(ANeuroPilotTFLite_createAdv);
	L(ANeuroPilotTFLite_getTensorCount); L(ANeuroPilotTFLite_getTensorByteSize);
	L(ANeuroPilotTFLite_setInputTensorData); L(ANeuroPilotTFLite_getOutputTensorData);
	L(ANeuroPilotTFLite_invoke); L(ANeuroPilotTFLite_free);
#undef L
	TFLOpt *o = NULL;
	TFL *t = NULL;
	int r = ANeuroPilotTFLiteOptions_create(&o);
	if (!r)
		r = ANeuroPilotTFLiteOptions_setAccelerationMode(o, mode);
	double t0 = now_ms();
	if (!r)
		r = ANeuroPilotTFLite_createAdv(&t, argv[optind], o);
	double tc = now_ms() - t0;
	if (r || !t) {
		printf("create (%s): %d\n", mname, r);
		return 1;
	}
	int32_t nin = 0, nout = 0;
	ANeuroPilotTFLite_getTensorCount(t, IN, &nin);
	ANeuroPilotTFLite_getTensorCount(t, OUT, &nout);
	if (argc - optind - 1 != nin) {
		printf("the model has %d inputs, %d given\n", nin, argc - optind - 1);
		return 1;
	}
	for (int i = 0; i < nin; i++) {
		size_t sz = 0;
		ANeuroPilotTFLite_getTensorByteSize(t, IN, i, &sz);
		FILE *f = fopen(argv[optind + 1 + i], "rb");
		void *d = malloc(sz);
		if (!f || fread(d, 1, sz, f) != sz) {
			printf("input %d: need %zu bytes from %s\n", i, sz, argv[optind + 1 + i]);
			return 1;
		}
		fclose(f);
		r = ANeuroPilotTFLite_setInputTensorData(t, i, d, sz);
		if (r) {
			printf("setInputTensorData %d: %d\n", i, r);
			return 1;
		}
	}
	double first = 0, sum = 0, best = 1e9, c0 = 0;
	for (int k = 0; k < runs; k++) {
		if (k == 1)
			c0 = cpu_ms();
		t0 = now_ms();
		r = ANeuroPilotTFLite_invoke(t);
		double dt = now_ms() - t0;
		if (r) {
			printf("invoke: %d\n", r);
			return 1;
		}
		if (!k) {
			first = dt;
			continue;
		}
		sum += dt;
		best = dt < best ? dt : best;
	}
	double cpu = (cpu_ms() - c0) / (runs - 1);
	printf("%s: create %.0f ms, first run %.2f ms, then %.2f ms avg / %.2f min (%d runs), "
	       "process CPU time %.2f ms per run\n", mname, tc, first, sum / (runs - 1), best, runs - 1, cpu);
	for (int i = 0; i < nout; i++) {
		size_t sz = 0;
		char fn[256];
		ANeuroPilotTFLite_getTensorByteSize(t, OUT, i, &sz);
		void *d = malloc(sz);
		r = ANeuroPilotTFLite_getOutputTensorData(t, i, d, sz);
		snprintf(fn, sizeof(fn), "%s.%d", prefix, i);
		FILE *f = fopen(fn, "wb");
		if (f) {
			fwrite(d, 1, sz, f);
			fclose(f);
		}
		printf("output %d: %zu bytes -> %s (%d)\n", i, sz, fn, r);
	}
	ANeuroPilotTFLite_free(t);
	ANeuroPilotTFLiteOptions_free(o);
	return 0;
}
