// SPDX-License-Identifier: GPL-2.0
/*
 * neuron_bench - checks and timings of the stock NeuroPilot runtime
 * (libneuron_adapter.so in the bionic chroot) on a Neuron device.
 *
 *   neuron_bench [-d DEVICE] [-n RUNS] [TEST...]
 *
 * DEVICE: default mtk-dsp (the VPU). TEST (default: all of them):
 *   conv  CONV_2D 1x9x9x8 -> 16, 3x3, stride 1, SAME, ReLU
 *   dw    DEPTHWISE_CONV_2D 1x9x9x16, 3x3, stride 2, SAME, ReLU
 *   big   CONV_2D 1x56x56x64 -> 64, 3x3, stride 1, SAME (115.6 M multiply-adds)
 *   mnet  MobileNet v1 1.0 224 (conv + 13 depthwise-separable blocks + average
 *         pool + 1x1 classifier to 1001, 569 M multiply-adds), random weights
 *   ops   which operation types the device accepts
 *
 * All tensors are TENSOR_QUANT8_ASYMM (the VPU takes nothing else). Every
 * result is compared with a CPU reference that requantizes like the NNAPI /
 * TFLite reference kernels (gemmlowp fixed point). The reference runs on one
 * big core (plain C, compiler vectorization) and is timed for scale only: an
 * optimized CPU library would be several times faster than it.
 * The output scale of each layer is calibrated on the reference output, so
 * that random weights keep the activations alive through a whole network.
 *
 * Build: NDK clang --target=aarch64-linux-android30 -O3 -march=armv8.2-a+dotprod
 */
#define _GNU_SOURCE
#include <android/NeuralNetworksTypes.h>
#include <dlfcn.h>
#include <math.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

typedef struct NeuronModel NeuronModel;
typedef struct NeuronCompilation NeuronCompilation;
typedef struct NeuronExecution NeuronExecution;
typedef struct NeuronDevice NeuronDevice;

static int (*Neuron_getDeviceCount)(uint32_t *);
static int (*Neuron_getDevice)(uint32_t, NeuronDevice **);
static int (*NeuronDevice_getName)(const NeuronDevice *, const char **);
static int (*NeuronModel_create)(NeuronModel **);
static int (*NeuronModel_addOperand)(NeuronModel *, const ANeuralNetworksOperandType *);
static int (*NeuronModel_setOperandValue)(NeuronModel *, int32_t, const void *, size_t);
static int (*NeuronModel_addOperation)(NeuronModel *, int32_t, uint32_t, const uint32_t *, uint32_t, const uint32_t *);
static int (*NeuronModel_identifyInputsAndOutputs)(NeuronModel *, uint32_t, const uint32_t *, uint32_t, const uint32_t *);
static int (*NeuronModel_finish)(NeuronModel *);
static void (*NeuronModel_free)(NeuronModel *);
static int (*NeuronModel_getSupportedOperationsForDevices)(const NeuronModel *, const NeuronDevice *const *, uint32_t, bool *);
static int (*NeuronCompilation_createForDevices)(NeuronModel *, const NeuronDevice *const *, uint32_t, NeuronCompilation **);
static int (*NeuronCompilation_finish)(NeuronCompilation *);
static void (*NeuronCompilation_free)(NeuronCompilation *);
static int (*NeuronExecution_create)(NeuronCompilation *, NeuronExecution **);
static int (*NeuronExecution_setInput)(NeuronExecution *, int32_t, const void *, const void *, size_t);
static int (*NeuronExecution_setOutput)(NeuronExecution *, int32_t, const void *, void *, size_t);
static int (*NeuronExecution_compute)(NeuronExecution *);
static void (*NeuronExecution_free)(NeuronExecution *);

static int load_api(void)
{
	void *lib = dlopen("libneuron_adapter.so", RTLD_NOW);

	if (!lib) {
		printf("dlopen: %s\n", dlerror());
		return -1;
	}
#define L(n) do { *(void **)&n = dlsym(lib, #n); if (!n) { printf("no symbol %s\n", #n); return -1; } } while (0)
	L(Neuron_getDeviceCount); L(Neuron_getDevice); L(NeuronDevice_getName);
	L(NeuronModel_create); L(NeuronModel_addOperand); L(NeuronModel_setOperandValue);
	L(NeuronModel_addOperation); L(NeuronModel_identifyInputsAndOutputs);
	L(NeuronModel_finish); L(NeuronModel_free); L(NeuronModel_getSupportedOperationsForDevices);
	L(NeuronCompilation_createForDevices); L(NeuronCompilation_finish); L(NeuronCompilation_free);
	L(NeuronExecution_create); L(NeuronExecution_setInput); L(NeuronExecution_setOutput);
	L(NeuronExecution_compute); L(NeuronExecution_free);
#undef L
	return 0;
}

static double now_ms(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

static uint32_t rs = 2463534242u;
static uint32_t rnd(void)
{
	rs ^= rs << 13;
	rs ^= rs >> 17;
	rs ^= rs << 5;
	return rs;
}

/* the reference runs on one big core (6, 7: Cortex-A76) */
static void pin(int cpu)
{
	cpu_set_t s;

	CPU_ZERO(&s);
	if (cpu >= 0) {
		CPU_SET(cpu, &s);
	} else {
		for (int i = 0; i < 8; i++)
			CPU_SET(i, &s);
	}
	sched_setaffinity(0, sizeof(s), &s);
}

/* ---- fixed-point requantization of the NNAPI/TFLite reference kernels ---- */
static void quantize_multiplier(double m, int32_t *qm, int *shift)
{
	if (m == 0) {
		*qm = 0;
		*shift = 0;
		return;
	}
	double q = frexp(m, shift);
	int64_t f = llround(q * (double)(1LL << 31));

	if (f == (1LL << 31)) {
		f /= 2;
		++*shift;
	}
	if (*shift < -31) {
		*shift = 0;
		f = 0;
	}
	*qm = (int32_t)f;
}

static int32_t srdhm(int32_t a, int32_t b)
{
	if (a == b && a == INT32_MIN)
		return INT32_MAX;
	int64_t ab = (int64_t)a * b;
	int32_t nudge = ab >= 0 ? (1 << 30) : (1 - (1 << 30));
	return (int32_t)((ab + nudge) / (1LL << 31));
}

static int32_t rdbpot(int32_t x, int e)
{
	int32_t mask = (int32_t)((1LL << e) - 1), rem = x & mask;
	int32_t thr = (mask >> 1) + (x < 0);
	return (x >> e) + (rem > thr);
}

static int32_t requant(int32_t x, int32_t qm, int shift)
{
	int l = shift > 0 ? shift : 0, r = shift > 0 ? 0 : -shift;
	return rdbpot(srdhm(x * (1 << l), qm), r);
}

/* ---- model building ---- */
struct T {			/* NHWC tensor, N = 1 */
	int h, w, c;
	float s;
	int zp;
	uint8_t *d;		/* reference values */
	uint32_t idx;		/* operand in the model */
};

static NeuronModel *M;
static uint32_t nopd;
static int merr;
static double cpu_ms, macs;

static uint32_t opnd(int type, uint32_t rank, const uint32_t *dims, float s, int32_t zp)
{
	ANeuralNetworksOperandType t = { type, rank, dims, s, zp };

	merr |= NeuronModel_addOperand(M, &t);
	return nopd++;
}

static uint32_t scalar(int32_t v)
{
	uint32_t i = opnd(ANEURALNETWORKS_INT32, 0, NULL, 0, 0);

	merr |= NeuronModel_setOperandValue(M, i, &v, sizeof(v));
	return i;
}

static uint32_t tensor(int h, int w, int c, float s, int zp)
{
	uint32_t d[4] = { 1, h, w, c };

	return opnd(ANEURALNETWORKS_TENSOR_QUANT8_ASYMM, 4, d, s, zp);
}

static void new_model(void)
{
	M = NULL;
	nopd = 0;
	merr = NeuronModel_create(&M);
	cpu_ms = 0;
	macs = 0;
}

static struct T input(int h, int w, int c)
{
	struct T t = { h, w, c, 1.0f / 64, 128, malloc(h * w * c), 0 };

	for (int i = 0; i < h * w * c; i++)
		t.d[i] = rnd() & 0xff;
	t.idx = tensor(h, w, c, t.s, t.zp);
	return t;
}

/*
 * k x k convolution (dw = 0) or depthwise convolution (dw = 1, multiplier 1),
 * implicit SAME padding: reference on the CPU, output scale calibrated on it,
 * then the same layer in the model. Weights, bias and the reference stay
 * allocated (the model refers to values over 128 bytes, it does not copy them).
 */
static struct T layer(const struct T *in, int dw, int cout, int k, int st, int relu)
{
	int H = in->h, W = in->w, C = in->c;
	struct T o;

	o.h = (H + st - 1) / st;
	o.w = (W + st - 1) / st;
	o.c = dw ? C : cout;
	int pt = (o.h - 1) * st + k - H, pl = (o.w - 1) * st + k - W;
	pt = pt > 0 ? pt / 2 : 0;
	pl = pl > 0 ? pl / 2 : 0;

	size_t wn = dw ? (size_t)k * k * o.c : (size_t)o.c * k * k * C;
	uint8_t *w = malloc(wn);
	int32_t *b = malloc(4 * o.c);
	const float ws = 1.0f / 128;
	const int wzp = 128;

	for (size_t i = 0; i < wn; i++)
		w[i] = rnd() & 0xff;
	for (int i = 0; i < o.c; i++)
		b[i] = (int32_t)(rnd() % 4001) - 2000;

	size_t on = (size_t)o.h * o.w * o.c;
	int32_t *acc = malloc(4 * on);
	double t0 = now_ms();

	pin(7);
	for (int y = 0; y < o.h; y++) {
		for (int x = 0; x < o.w; x++) {
			int32_t *a = acc + ((size_t)y * o.w + x) * o.c;

			for (int oc = 0; oc < o.c; oc++)
				a[oc] = b[oc];
			for (int ky = 0; ky < k; ky++) {
				int iy = y * st - pt + ky;

				if (iy < 0 || iy >= H)
					continue;
				for (int kx = 0; kx < k; kx++) {
					int ix = x * st - pl + kx;

					if (ix < 0 || ix >= W)
						continue;
					const uint8_t *ip = in->d + ((size_t)iy * W + ix) * C;

					if (dw) {
						const uint8_t *wp = w + ((size_t)ky * k + kx) * o.c;

						for (int c = 0; c < C; c++)
							a[c] += (ip[c] - in->zp) * (wp[c] - wzp);
						continue;
					}
					for (int oc = 0; oc < o.c; oc++) {
						const uint8_t *wp = w + (((size_t)oc * k + ky) * k + kx) * C;
						int32_t s = 0;

						for (int c = 0; c < C; c++)
							s += (ip[c] - in->zp) * (wp[c] - wzp);
						a[oc] += s;
					}
				}
			}
		}
	}
	pin(-1);
	cpu_ms += now_ms() - t0;
	macs += (double)on * k * k * (dw ? 1 : C);

	/* calibration: ReLU -> [0, max] on 0..255; none -> [-max, max] around 128 */
	int64_t amax = 512;
	for (size_t i = 0; i < on; i++) {
		int64_t v = relu ? acc[i] : llabs((long long)acc[i]);

		if (v > amax)
			amax = v;
	}
	float ips = in->s * ws;	/* computed in float like NNAPI does */
	o.s = (float)(amax * (double)ips / (relu ? 255 : 127));
	o.zp = relu ? 0 : 128;
	int32_t qm;
	int sh;
	quantize_multiplier((double)(ips / o.s), &qm, &sh);
	o.d = malloc(on);
	for (size_t i = 0; i < on; i++) {
		int32_t v = requant(acc[i], qm, sh) + o.zp;

		o.d[i] = v < (relu ? o.zp : 0) ? (relu ? o.zp : 0) : v > 255 ? 255 : v;
	}
	free(acc);

	uint32_t wd[4] = { dw ? 1 : o.c, k, k, dw ? o.c : C }, bd[1] = { o.c };
	uint32_t wi = opnd(ANEURALNETWORKS_TENSOR_QUANT8_ASYMM, 4, wd, ws, wzp);
	merr |= NeuronModel_setOperandValue(M, wi, w, wn);
	uint32_t bi = opnd(ANEURALNETWORKS_TENSOR_INT32, 1, bd, ips, 0);
	merr |= NeuronModel_setOperandValue(M, bi, b, 4 * o.c);
	o.idx = tensor(o.h, o.w, o.c, o.s, o.zp);
	uint32_t ins[8], n = 0;
	ins[n++] = in->idx;
	ins[n++] = wi;
	ins[n++] = bi;
	ins[n++] = scalar(ANEURALNETWORKS_PADDING_SAME);
	ins[n++] = scalar(st);
	ins[n++] = scalar(st);
	if (dw)
		ins[n++] = scalar(1);
	ins[n++] = scalar(relu ? ANEURALNETWORKS_FUSED_RELU : ANEURALNETWORKS_FUSED_NONE);
	merr |= NeuronModel_addOperation(M, dw ? ANEURALNETWORKS_DEPTHWISE_CONV_2D : ANEURALNETWORKS_CONV_2D,
					 n, ins, 1, &o.idx);
	return o;
}

/* global average pool (VALID, filter = whole plane): output keeps the scale */
static struct T avgpool(const struct T *in)
{
	struct T o = { 1, 1, in->c, in->s, in->zp, malloc(in->c), 0 };
	int n = in->h * in->w;

	for (int c = 0; c < in->c; c++) {
		int32_t a = 0;

		for (int i = 0; i < n; i++)
			a += in->d[(size_t)i * in->c + c];
		a = (a + n / 2) / n;
		o.d[c] = a > 255 ? 255 : a;
	}
	o.idx = tensor(1, 1, o.c, o.s, o.zp);
	uint32_t ins[7] = { in->idx, scalar(ANEURALNETWORKS_PADDING_VALID), scalar(1), scalar(1),
			    scalar(in->w), scalar(in->h), scalar(ANEURALNETWORKS_FUSED_NONE) };
	merr |= NeuronModel_addOperation(M, ANEURALNETWORKS_AVERAGE_POOL_2D, 7, ins, 1, &o.idx);
	return o;
}

/* finish the model, compile it for dev, run it `runs` times, compare */
static int run(const char *name, const NeuronDevice *dev, const struct T *in, const struct T *out, int runs)
{
	NeuronCompilation *c = NULL;
	size_t in_n = (size_t)in->h * in->w * in->c, on = (size_t)out->h * out->w * out->c;
	uint8_t *res = calloc(1, on);
	int r;

	merr |= NeuronModel_identifyInputsAndOutputs(M, 1, &in->idx, 1, &out->idx);
	merr |= NeuronModel_finish(M);
	if (merr) {
		printf("%s: model rejected (%d)\n", name, merr);
		return -1;
	}
	double t0 = now_ms();
	r = NeuronCompilation_createForDevices(M, &dev, 1, &c);
	if (!r)
		r = NeuronCompilation_finish(c);
	double tc = now_ms() - t0;
	if (r) {
		printf("%s: compilation failed (%d)\n", name, r);
		NeuronModel_free(M);
		return -1;
	}
	double first = 0, best = 1e9, sum = 0;
	int fails = 0;
	for (int i = 0; i < runs; i++) {
		NeuronExecution *e = NULL;

		t0 = now_ms();
		r = NeuronExecution_create(c, &e);
		r |= NeuronExecution_setInput(e, 0, NULL, in->d, in_n);
		r |= NeuronExecution_setOutput(e, 0, NULL, res, on);
		if (!r)
			r = NeuronExecution_compute(e);
		NeuronExecution_free(e);
		double dt = now_ms() - t0;

		if (r) {
			printf("%s: run %d failed (%d)\n", name, i, r);
			if (++fails > 2)
				break;
			continue;
		}
		if (i == 0) {
			first = dt;
			continue;
		}
		sum += dt;
		best = dt < best ? dt : best;
	}
	size_t eq = 0, off1 = 0;
	int maxd = 0;
	for (size_t i = 0; i < on; i++) {
		int d = abs(res[i] - out->d[i]);

		eq += d == 0;
		off1 += d == 1;
		if (d > maxd)
			maxd = d;
	}
	int n = runs - 1 - fails;
	double avg = n > 0 ? sum / n : first;
	printf("%s: %.1f M multiply-adds, compile %.0f ms, first run %.2f ms, then %.2f ms avg / %.2f min "
	       "(%d runs) = %.1f GMAC/s; CPU reference (1 core, plain C) %.1f ms\n",
	       name, macs / 1e6, tc, first, avg, n > 0 ? best : first, n, macs / avg / 1e6, cpu_ms);
	printf("%s: output %zu values: %zu exact, %zu off by 1, max diff %d -> %s\n",
	       name, on, eq, off1, maxd, maxd <= 1 && fails == 0 ? "OK" : "MISMATCH");
	NeuronCompilation_free(c);
	NeuronModel_free(M);
	return maxd <= 1 && fails == 0 ? 0 : -1;
}

/* ---- operation support ---- */
static void ops(const NeuronDevice *dev)
{
	static const struct { int code; const char *name; } list[] = {
		{ ANEURALNETWORKS_CONV_2D, "CONV_2D" },
		{ ANEURALNETWORKS_DEPTHWISE_CONV_2D, "DEPTHWISE_CONV_2D" },
		{ ANEURALNETWORKS_AVERAGE_POOL_2D, "AVERAGE_POOL_2D" },
		{ ANEURALNETWORKS_MAX_POOL_2D, "MAX_POOL_2D" },
		{ ANEURALNETWORKS_ADD, "ADD" },
		{ ANEURALNETWORKS_MUL, "MUL" },
		{ ANEURALNETWORKS_CONCATENATION, "CONCATENATION" },
		{ ANEURALNETWORKS_RESHAPE, "RESHAPE" },
		{ ANEURALNETWORKS_FULLY_CONNECTED, "FULLY_CONNECTED" },
		{ ANEURALNETWORKS_SOFTMAX, "SOFTMAX" },
		{ ANEURALNETWORKS_LOGISTIC, "LOGISTIC" },
		{ ANEURALNETWORKS_TANH, "TANH" },
		{ ANEURALNETWORKS_RELU6, "RELU6" },
		{ ANEURALNETWORKS_RESIZE_BILINEAR, "RESIZE_BILINEAR" },
		{ ANEURALNETWORKS_RESIZE_NEAREST_NEIGHBOR, "RESIZE_NEAREST_NEIGHBOR" },
		{ ANEURALNETWORKS_TRANSPOSE_CONV_2D, "TRANSPOSE_CONV_2D" },
		{ ANEURALNETWORKS_DEQUANTIZE, "DEQUANTIZE" },
		{ 1000, "CONV_2D dilated 2" },
		{ ANEURALNETWORKS_PAD, "PAD" },
		{ ANEURALNETWORKS_MEAN, "MEAN" },
		{ ANEURALNETWORKS_STRIDED_SLICE, "STRIDED_SLICE" },
		{ ANEURALNETWORKS_SPACE_TO_DEPTH, "SPACE_TO_DEPTH" },
		{ ANEURALNETWORKS_DEPTH_TO_SPACE, "DEPTH_TO_SPACE" },
		{ ANEURALNETWORKS_PRELU, "PRELU" },
		{ ANEURALNETWORKS_HARD_SWISH, "HARD_SWISH" },
		{ ANEURALNETWORKS_SUB, "SUB" },
		{ ANEURALNETWORKS_MAXIMUM, "MAXIMUM" },
		{ ANEURALNETWORKS_L2_NORMALIZATION, "L2_NORMALIZATION" },
		{ ANEURALNETWORKS_ARGMAX, "ARGMAX" },
	};
	int n = sizeof(list) / sizeof(list[0]);
	bool sup[1] = { 0 };
	if (n > 40)
		return;
	static const bool nhwc = false;

	static uint8_t w8[8 * 3 * 3 * 8], w1[3 * 3 * 8], fcw[8 * 512];
	static int32_t b8[8];
	uint32_t d4[4], d1[1], d2[2];
	/* one model per operation, reading x [1,8,8,8] (scale 1/64, zero 128) */
	for (int i = 0; i < n; i++) {
		uint32_t ins[12], k = 0, out;
		int code = list[i].code;

		new_model();
		uint32_t x = tensor(8, 8, 8, 1.0f / 64, 128);
		ins[k++] = x;
		switch (code) {
		case 1000: {	/* CONV_2D with dilation 2 (NNAPI 1.2 form) */
			d4[0] = 8; d4[1] = 3; d4[2] = 3; d4[3] = 8;
			uint32_t wi = opnd(ANEURALNETWORKS_TENSOR_QUANT8_ASYMM, 4, d4, 1.0f / 128, 128);
			merr |= NeuronModel_setOperandValue(M, wi, w8, sizeof(w8));
			d1[0] = 8;
			uint32_t bi = opnd(ANEURALNETWORKS_TENSOR_INT32, 1, d1, 1.0f / 64 / 128, 0);
			merr |= NeuronModel_setOperandValue(M, bi, b8, sizeof(b8));
			ins[k++] = wi;
			ins[k++] = bi;
			ins[k++] = scalar(ANEURALNETWORKS_PADDING_SAME);
			ins[k++] = scalar(1);
			ins[k++] = scalar(1);
			ins[k++] = scalar(ANEURALNETWORKS_FUSED_NONE);
			ins[k] = opnd(ANEURALNETWORKS_BOOL, 0, NULL, 0, 0);
			merr |= NeuronModel_setOperandValue(M, ins[k++], &nhwc, 1);
			ins[k++] = scalar(2);
			ins[k++] = scalar(2);
			out = tensor(8, 8, 8, 0.05f, 128);
			code = ANEURALNETWORKS_CONV_2D;
			break;
		}
		case ANEURALNETWORKS_PAD: {
			d2[0] = 4; d2[1] = 2;
			uint32_t pi = opnd(ANEURALNETWORKS_TENSOR_INT32, 2, d2, 0, 0);
			static const int32_t pads[8] = { 0, 0, 1, 1, 1, 1, 0, 0 };
			merr |= NeuronModel_setOperandValue(M, pi, pads, sizeof(pads));
			ins[k++] = pi;
			out = tensor(10, 10, 8, 1.0f / 64, 128);
			break;
		}
		case ANEURALNETWORKS_MEAN: {
			d1[0] = 2;
			uint32_t ai = opnd(ANEURALNETWORKS_TENSOR_INT32, 1, d1, 0, 0);
			static const int32_t axes[2] = { 1, 2 };
			merr |= NeuronModel_setOperandValue(M, ai, axes, sizeof(axes));
			ins[k++] = ai;
			ins[k++] = scalar(1);
			out = tensor(1, 1, 8, 1.0f / 64, 128);
			break;
		}
		case ANEURALNETWORKS_STRIDED_SLICE: {
			static const int32_t b4[4] = { 0, 0, 0, 0 }, e4[4] = { 1, 8, 8, 8 }, s4[4] = { 1, 2, 2, 1 };
			const int32_t *v[3] = { b4, e4, s4 };
			for (int j = 0; j < 3; j++) {
				d1[0] = 4;
				ins[k] = opnd(ANEURALNETWORKS_TENSOR_INT32, 1, d1, 0, 0);
				merr |= NeuronModel_setOperandValue(M, ins[k++], v[j], 16);
			}
			ins[k++] = scalar(0);
			ins[k++] = scalar(0);
			ins[k++] = scalar(0);
			out = tensor(4, 4, 8, 1.0f / 64, 128);
			break;
		}
		case ANEURALNETWORKS_SPACE_TO_DEPTH:
			ins[k++] = scalar(2);
			out = tensor(4, 4, 32, 1.0f / 64, 128);
			break;
		case ANEURALNETWORKS_DEPTH_TO_SPACE:
			ins[k++] = scalar(2);
			out = tensor(16, 16, 2, 1.0f / 64, 128);
			break;
		case ANEURALNETWORKS_PRELU: {
			d1[0] = 8;
			uint32_t ai = opnd(ANEURALNETWORKS_TENSOR_QUANT8_ASYMM, 1, d1, 1.0f / 256, 0);
			static const uint8_t alpha[8] = { 64, 64, 64, 64, 64, 64, 64, 64 };
			merr |= NeuronModel_setOperandValue(M, ai, alpha, sizeof(alpha));
			ins[k++] = ai;
			out = tensor(8, 8, 8, 1.0f / 64, 128);
			break;
		}
		case ANEURALNETWORKS_HARD_SWISH:
			out = tensor(8, 8, 8, 1.0f / 64, 128);
			break;
		case ANEURALNETWORKS_SUB:
			ins[k++] = x;
			ins[k++] = scalar(ANEURALNETWORKS_FUSED_NONE);
			out = tensor(8, 8, 8, 1.0f / 32, 128);
			break;
		case ANEURALNETWORKS_MAXIMUM:
			ins[k++] = x;
			out = tensor(8, 8, 8, 1.0f / 64, 128);
			break;
		case ANEURALNETWORKS_L2_NORMALIZATION:
			out = tensor(8, 8, 8, 1.0f / 128, 128);
			break;
		case ANEURALNETWORKS_ARGMAX:
			ins[k++] = scalar(3);
			d4[0] = 1; d4[1] = 8; d4[2] = 8;
			out = opnd(ANEURALNETWORKS_TENSOR_INT32, 3, d4, 0, 0);
			break;
		case ANEURALNETWORKS_CONV_2D:
		case ANEURALNETWORKS_DEPTHWISE_CONV_2D:
		case ANEURALNETWORKS_TRANSPOSE_CONV_2D: {
			int dw = code == ANEURALNETWORKS_DEPTHWISE_CONV_2D;
			d4[0] = dw ? 1 : 8; d4[1] = 3; d4[2] = 3; d4[3] = 8;
			uint32_t wi = opnd(ANEURALNETWORKS_TENSOR_QUANT8_ASYMM, 4, d4, 1.0f / 128, 128);
			merr |= NeuronModel_setOperandValue(M, wi, dw ? w1 : w8, dw ? sizeof(w1) : sizeof(w8));
			d1[0] = 8;
			uint32_t bi = opnd(ANEURALNETWORKS_TENSOR_INT32, 1, d1, 1.0f / 64 / 128, 0);
			merr |= NeuronModel_setOperandValue(M, bi, b8, sizeof(b8));
			ins[k++] = wi;
			ins[k++] = bi;
			if (code == ANEURALNETWORKS_TRANSPOSE_CONV_2D) {
				d1[0] = 4;
				uint32_t sh = opnd(ANEURALNETWORKS_TENSOR_INT32, 1, d1, 0, 0);
				int32_t shape[4] = { 1, 8, 8, 8 };
				merr |= NeuronModel_setOperandValue(M, sh, shape, sizeof(shape));
				ins[k++] = sh;
			}
			ins[k++] = scalar(ANEURALNETWORKS_PADDING_SAME);
			ins[k++] = scalar(1);
			ins[k++] = scalar(1);
			if (dw)
				ins[k++] = scalar(1);
			ins[k++] = scalar(ANEURALNETWORKS_FUSED_NONE);
			if (code == ANEURALNETWORKS_TRANSPOSE_CONV_2D) {
				ins[k] = opnd(ANEURALNETWORKS_BOOL, 0, NULL, 0, 0);
				merr |= NeuronModel_setOperandValue(M, ins[k++], &nhwc, 1);
			}
			out = tensor(8, 8, 8, 0.05f, 128);
			break;
		}
		case ANEURALNETWORKS_AVERAGE_POOL_2D:
		case ANEURALNETWORKS_MAX_POOL_2D:
			ins[k++] = scalar(ANEURALNETWORKS_PADDING_SAME);
			ins[k++] = scalar(2);
			ins[k++] = scalar(2);
			ins[k++] = scalar(2);
			ins[k++] = scalar(2);
			ins[k++] = scalar(ANEURALNETWORKS_FUSED_NONE);
			out = tensor(4, 4, 8, 1.0f / 64, 128);
			break;
		case ANEURALNETWORKS_ADD:
		case ANEURALNETWORKS_MUL:
			ins[k++] = x;
			ins[k++] = scalar(ANEURALNETWORKS_FUSED_NONE);
			out = tensor(8, 8, 8, 1.0f / 16, 128);
			break;
		case ANEURALNETWORKS_CONCATENATION:
			ins[k++] = x;
			ins[k++] = scalar(3);
			out = tensor(8, 8, 16, 1.0f / 64, 128);
			break;
		case ANEURALNETWORKS_RESHAPE: {
			d1[0] = 2;
			uint32_t sh = opnd(ANEURALNETWORKS_TENSOR_INT32, 1, d1, 0, 0);
			static const int32_t shape[2] = { 1, 512 };
			merr |= NeuronModel_setOperandValue(M, sh, shape, sizeof(shape));
			ins[k++] = sh;
			d2[0] = 1; d2[1] = 512;
			out = opnd(ANEURALNETWORKS_TENSOR_QUANT8_ASYMM, 2, d2, 1.0f / 64, 128);
			break;
		}
		case ANEURALNETWORKS_FULLY_CONNECTED: {
			d2[0] = 8; d2[1] = 512;
			uint32_t wi = opnd(ANEURALNETWORKS_TENSOR_QUANT8_ASYMM, 2, d2, 1.0f / 128, 128);
			merr |= NeuronModel_setOperandValue(M, wi, fcw, sizeof(fcw));
			d1[0] = 8;
			uint32_t bi = opnd(ANEURALNETWORKS_TENSOR_INT32, 1, d1, 1.0f / 64 / 128, 0);
			merr |= NeuronModel_setOperandValue(M, bi, b8, sizeof(b8));
			ins[k++] = wi;
			ins[k++] = bi;
			ins[k++] = scalar(ANEURALNETWORKS_FUSED_NONE);
			d2[0] = 1; d2[1] = 8;
			out = opnd(ANEURALNETWORKS_TENSOR_QUANT8_ASYMM, 2, d2, 0.5f, 128);
			break;
		}
		case ANEURALNETWORKS_SOFTMAX: {
			uint32_t b = opnd(ANEURALNETWORKS_FLOAT32, 0, NULL, 0, 0);
			float beta = 1.0f;
			merr |= NeuronModel_setOperandValue(M, b, &beta, sizeof(beta));
			ins[k++] = b;
			out = tensor(8, 8, 8, 1.0f / 256, 0);
			break;
		}
		case ANEURALNETWORKS_LOGISTIC:
			out = tensor(8, 8, 8, 1.0f / 256, 0);
			break;
		case ANEURALNETWORKS_TANH:
			out = tensor(8, 8, 8, 1.0f / 128, 128);
			break;
		case ANEURALNETWORKS_RELU6:
			out = tensor(8, 8, 8, 1.0f / 64, 128);
			break;
		case ANEURALNETWORKS_RESIZE_BILINEAR:
		case ANEURALNETWORKS_RESIZE_NEAREST_NEIGHBOR:
			ins[k++] = scalar(16);
			ins[k++] = scalar(16);
			ins[k] = opnd(ANEURALNETWORKS_BOOL, 0, NULL, 0, 0);
			merr |= NeuronModel_setOperandValue(M, ins[k++], &nhwc, 1);
			out = tensor(16, 16, 8, 1.0f / 64, 128);
			break;
		case ANEURALNETWORKS_DEQUANTIZE:
			d4[0] = 1; d4[1] = 8; d4[2] = 8; d4[3] = 8;
			out = opnd(ANEURALNETWORKS_TENSOR_FLOAT32, 4, d4, 0, 0);
			break;
		default:
			continue;
		}
		merr |= NeuronModel_addOperation(M, code, k, ins, 1, &out);
		merr |= NeuronModel_identifyInputsAndOutputs(M, 1, &x, 1, &out);
		merr |= NeuronModel_finish(M);
		int r = merr ? merr : NeuronModel_getSupportedOperationsForDevices(M, &dev, 1, sup);
		printf("ops:   %-24s %s\n", list[i].name, r ? "model rejected" : sup[0] ? "yes" : "no");
		NeuronModel_free(M);
	}
}

int main(int argc, char **argv)
{
	const char *devname = "mtk-dsp";
	int runs = 20, all = 1, opt;

	if (getenv("NPU_SHIM") && !getenv("LD_PRELOAD")) {
		setenv("LD_PRELOAD", getenv("NPU_SHIM"), 1);
		execv("/proc/self/exe", argv);
		perror("execv");
	}
	setvbuf(stdout, NULL, _IONBF, 0);
	if (getenv("NPU_CWD") && chdir(getenv("NPU_CWD")))
		perror("chdir");
	while ((opt = getopt(argc, argv, "d:n:")) != -1) {
		if (opt == 'd')
			devname = optarg;
		else if (opt == 'n')
			runs = atoi(optarg) > 1 ? atoi(optarg) : 2;
	}
	if (optind < argc)
		all = 0;
#define WANT(t) (all || ({ int _w = 0; for (int _i = optind; _i < argc; _i++) _w |= !strcmp(argv[_i], t); _w; }))
	if (load_api())
		return 1;

	NeuronDevice *dev = NULL;
	uint32_t n = 0;
	Neuron_getDeviceCount(&n);
	for (uint32_t i = 0; i < n; i++) {
		NeuronDevice *d = NULL;
		const char *name = "";

		Neuron_getDevice(i, &d);
		NeuronDevice_getName(d, &name);
		if (!strcmp(name, devname))
			dev = d;
	}
	if (!dev) {
		printf("no device %s\n", devname);
		return 1;
	}
	int bad = 0;

	if (WANT("ops"))
		ops(dev);
	if (WANT("conv")) {
		new_model();
		struct T x = input(9, 9, 8);
		struct T y = layer(&x, 0, 16, 3, 1, 1);
		bad |= run("conv", dev, &x, &y, runs);
	}
	if (WANT("dw")) {
		new_model();
		struct T x = input(9, 9, 16);
		struct T y = layer(&x, 1, 0, 3, 2, 1);
		bad |= run("dw", dev, &x, &y, runs);
	}
	if (WANT("big")) {
		new_model();
		struct T x = input(56, 56, 64);
		struct T y = layer(&x, 0, 64, 3, 1, 0);
		bad |= run("big", dev, &x, &y, runs);
	}
	if (WANT("mnet")) {
		static const struct { int c, s; } blk[13] = {
			{ 64, 1 }, { 128, 2 }, { 128, 1 }, { 256, 2 }, { 256, 1 }, { 512, 2 },
			{ 512, 1 }, { 512, 1 }, { 512, 1 }, { 512, 1 }, { 512, 1 }, { 1024, 2 }, { 1024, 1 },
		};
		new_model();
		struct T x = input(224, 224, 3);
		struct T t = layer(&x, 0, 32, 3, 2, 1);
		for (int i = 0; i < 13; i++) {
			struct T d = layer(&t, 1, 0, 3, blk[i].s, 1);
			t = layer(&d, 0, blk[i].c, 1, 1, 1);
		}
		struct T p = avgpool(&t);
		struct T y = layer(&p, 0, 1001, 1, 1, 0);
		bad |= run("mnet", dev, &x, &y, runs);
	}
	printf("neuron_bench: %s\n", bad ? "FAILED" : "all OK");
	return bad;
}
