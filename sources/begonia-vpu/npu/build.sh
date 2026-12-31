#!/bin/sh
# Build our NeuroPilot helpers with the Android NDK (bionic, Android 11):
# libnpushim.so (stock vpu 3.0/ION ABI -> mt6785_vpu), neuron_probe,
# neuron_bench, tflite_run, tflite_serve.  The NDK toolchain is unpacked on demand into
# NDK_DIR (default /tmp/begonia-ndk: tmpfs, not the USB HDD).
# usage: build.sh [OUTDIR]   (default: this directory)
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=${1:-$HERE}
NDK_DIR=${NDK_DIR:-/tmp/begonia-ndk}
B=$NDK_DIR/android-ndk-r30/toolchains/llvm/prebuilt/linux-x86_64/bin
[ -x "$B/clang" ] || sh "$HERE/ndk-unpack.sh" "$NDK_DIR" >/dev/null
CC="$B/clang --target=aarch64-linux-android30"
mkdir -p "$OUT"
$CC -O2 -Wall -Wextra -Wno-unused-parameter -fPIC -shared -o "$OUT/libnpushim.so" "$HERE/npushim.c"
$CC -O2 -Wall -o "$OUT/neuron_probe" "$HERE/neuron_probe.c"
$CC -O3 -march=armv8.2-a+dotprod -Wall -o "$OUT/neuron_bench" "$HERE/neuron_bench.c" -lm
$CC -O2 -Wall -o "$OUT/tflite_run" "$HERE/tflite_run.c"
$CC -O2 -Wall -Wextra -o "$OUT/tflite_serve" "$HERE/tflite_serve.c"
ls -l "$OUT/libnpushim.so" "$OUT/neuron_probe" "$OUT/neuron_bench" "$OUT/tflite_run" "$OUT/tflite_serve"
