#!/bin/sh
# Unpack only the aarch64 LLVM toolchain of the Android NDK (about 1.6 GB,
# 8.5k files) into DIR - a tmpfs or SSD, not the USB HDD.
# usage: ndk-unpack.sh DIR [ZIP]  -> DIR/android-ndk-r30/toolchains/llvm/prebuilt/linux-x86_64/bin/clang
set -e
D=$1; Z=${2:-$HOME/src/android-ndk/android-ndk-r30-linux.zip}
P=android-ndk-r30/toolchains/llvm/prebuilt/linux-x86_64
mkdir -p "$D"
cd "$D"
unzip -q -o "$Z" "$P/*" \
	-x "$P/sysroot/usr/lib/arm-linux-androideabi/*" "$P/sysroot/usr/lib/i686-linux-android/*" \
	"$P/sysroot/usr/lib/x86_64-linux-android/*" "$P/sysroot/usr/lib/riscv64-linux-android/*" \
	"$P/lib/clang/*/lib/linux/*x86_64*" "$P/lib/clang/*/lib/linux/*i686*" \
	"$P/lib/clang/*/lib/linux/*arm-*" "$P/lib/clang/*/lib/linux/*riscv*" "$P/python3/*"
"$D/$P/bin/clang" --version | head -1
