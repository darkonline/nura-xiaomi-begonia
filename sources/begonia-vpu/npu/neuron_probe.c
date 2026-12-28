// SPDX-License-Identifier: GPL-2.0
/*
 * neuron_probe - first test of the stock MediaTek NeuroPilot runtime
 * (libneuron_adapter.so from the user's vendor backup) in a bionic chroot.
 *
 * Lists the Neuron devices and runs one ADD of two float32 tensors on every
 * device whose name does not contain "vpu" (the VPU needs the stock vpu 3.0
 * ioctl ABI, which mt6785_vpu does not have yet), or on the device named in
 * argv[1].
 *
 * The Neuron Adapter API mirrors NNAPI (NeuronModel_* = ANeuralNetworksModel_*,
 * same operand/operation codes and NeuronOperandType layout), so the NDK's
 * NeuralNetworksTypes.h gives the types. Functions are looked up with dlsym,
 * so a missing dependency shows up as a readable dlerror().
 *
 * Build: NDK clang --target=aarch64-linux-android30 (Android 11 bionic).
 */
#include <android/NeuralNetworksTypes.h>
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef struct NeuronModel NeuronModel;
typedef struct NeuronCompilation NeuronCompilation;
typedef struct NeuronExecution NeuronExecution;
typedef struct NeuronDevice NeuronDevice;

static void *lib;
#define SYM(ret, name, args) \
	static ret(*name) args; \
	name = (ret(*) args)dlsym(lib, #name); \
	if (!name) { printf("no symbol %s\n", #name); return 1; }

int main(int argc, char **argv)
{
	const char *only = argc > 1 ? argv[1] : NULL;
	/* NPU_SHIM=<library>: re-run with it in LD_PRELOAD (the variable must not
	 * reach the host tools that start the chroot) */
	if (getenv("NPU_SHIM") && !getenv("LD_PRELOAD")) {
		setenv("LD_PRELOAD", getenv("NPU_SHIM"), 1);
		execv("/proc/self/exe", argv);
		perror("execv");
	}
	setvbuf(stdout, NULL, _IONBF, 0);
	printf("neuron_probe start\n");
	lib = dlopen("libneuron_adapter.so", RTLD_NOW);
	if (!lib) {
		printf("dlopen: %s\n", dlerror());
		return 1;
	}
	SYM(int, Neuron_getVersion, (uint8_t *));
	SYM(int, Neuron_getDeviceCount, (uint32_t *));
	SYM(int, Neuron_getDevice, (uint32_t, NeuronDevice **));
	SYM(int, NeuronDevice_getName, (const NeuronDevice *, const char **));
	SYM(int, NeuronModel_create, (NeuronModel **));
	SYM(int, NeuronModel_addOperand, (NeuronModel *, const ANeuralNetworksOperandType *));
	SYM(int, NeuronModel_setOperandValue, (NeuronModel *, int32_t, const void *, size_t));
	SYM(int, NeuronModel_addOperation, (NeuronModel *, int32_t, uint32_t, const uint32_t *, uint32_t, const uint32_t *));
	SYM(int, NeuronModel_identifyInputsAndOutputs, (NeuronModel *, uint32_t, const uint32_t *, uint32_t, const uint32_t *));
	SYM(int, NeuronModel_finish, (NeuronModel *));
	SYM(void, NeuronModel_free, (NeuronModel *));
	SYM(int, NeuronCompilation_createForDevices, (NeuronModel *, const NeuronDevice *const *, uint32_t, NeuronCompilation **));
	SYM(int, NeuronCompilation_finish, (NeuronCompilation *));
	SYM(void, NeuronCompilation_free, (NeuronCompilation *));
	SYM(int, NeuronExecution_create, (NeuronCompilation *, NeuronExecution **));
	SYM(int, NeuronExecution_setInput, (NeuronExecution *, int32_t, const void *, const void *, size_t));
	SYM(int, NeuronExecution_setOutput, (NeuronExecution *, int32_t, const void *, void *, size_t));
	SYM(int, NeuronExecution_compute, (NeuronExecution *));
	SYM(void, NeuronExecution_free, (NeuronExecution *));

	uint8_t ver[16] = { 0 };
	printf("Neuron_getVersion: %d, %u.%u.%u\n", Neuron_getVersion(ver), ver[0], ver[1], ver[2]);
	uint32_t n = 0;
	int r = Neuron_getDeviceCount(&n);
	printf("devices: %u (ret %d)\n", n, r);

	for (uint32_t d = 0; d < n; d++) {
		NeuronDevice *dev = NULL;
		const char *name = "?";
		Neuron_getDevice(d, &dev);
		NeuronDevice_getName(dev, &name);
		printf("[%u] %s\n", d, name);
		if (only ? strcmp(name, only) != 0 : strstr(name, "vpu") != NULL) {
			printf("    skipped\n");
			continue;
		}

		for (int q = 0; q < 2; q++) {
		/* out = a + b, [4], fused activation NONE; q: float32 or quant8 (scale 1, zero 0) */
		uint32_t dims[1] = { 4 };
		ANeuralNetworksOperandType t = { q ? ANEURALNETWORKS_TENSOR_QUANT8_ASYMM : ANEURALNETWORKS_TENSOR_FLOAT32, 1, dims, q ? 1.0f : 0.0f, 0 };
		ANeuralNetworksOperandType s = { ANEURALNETWORKS_INT32, 0, NULL, 0.0f, 0 };
		NeuronModel *m = NULL;
		int32_t act = ANEURALNETWORKS_FUSED_NONE;
		uint32_t ins[3] = { 0, 1, 2 }, outs[1] = { 3 }, mins[2] = { 0, 1 };
		printf("    %s ADD\n", q ? "quant8" : "float32");
		r = NeuronModel_create(&m);
		r |= NeuronModel_addOperand(m, &t);
		r |= NeuronModel_addOperand(m, &t);
		r |= NeuronModel_addOperand(m, &s);
		r |= NeuronModel_addOperand(m, &t);
		r |= NeuronModel_setOperandValue(m, 2, &act, sizeof(act));
		r |= NeuronModel_addOperation(m, ANEURALNETWORKS_ADD, 3, ins, 1, outs);
		r |= NeuronModel_identifyInputsAndOutputs(m, 2, mins, 1, outs);
		r |= NeuronModel_finish(m);
		printf("    model: %d\n", r);
		if (r)
			continue;

		NeuronCompilation *c = NULL;
		const NeuronDevice *devs[1] = { dev };
		r = NeuronCompilation_createForDevices(m, devs, 1, &c);
		if (!r)
			r = NeuronCompilation_finish(c);
		printf("    compilation: %d\n", r);
		if (r) {
			NeuronModel_free(m);
			continue;
		}

		float a[4] = { 1, 2, 3, 4 }, b[4] = { 10, 20, 30, 40.5f }, o[4] = { 0 };
		uint8_t qa[4] = { 1, 2, 3, 4 }, qb[4] = { 10, 20, 30, 40 }, qo[4] = { 0 };
		NeuronExecution *e = NULL;
		r = NeuronExecution_create(c, &e);
		if (q) {
			r |= NeuronExecution_setInput(e, 0, NULL, qa, sizeof(qa));
			r |= NeuronExecution_setInput(e, 1, NULL, qb, sizeof(qb));
			r |= NeuronExecution_setOutput(e, 0, NULL, qo, sizeof(qo));
		} else {
			r |= NeuronExecution_setInput(e, 0, NULL, a, sizeof(a));
			r |= NeuronExecution_setInput(e, 1, NULL, b, sizeof(b));
			r |= NeuronExecution_setOutput(e, 0, NULL, o, sizeof(o));
		}
		printf("    execution setup: %d\n", r);
		if (!r && !getenv("NPU_NO_COMPUTE"))
			r = NeuronExecution_compute(e);
		if (q)
			printf("    compute: %d -> %u %u %u %u (expect 11 22 33 44)\n", r, qo[0], qo[1], qo[2], qo[3]);
		else
			printf("    compute: %d -> %g %g %g %g (expect 11 22 33 44.5)\n", r, o[0], o[1], o[2], o[3]);
		NeuronExecution_free(e);
		NeuronCompilation_free(c);
		NeuronModel_free(m);
		}
	}
	return 0;
}
