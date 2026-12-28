#!/bin/sh
# Run a program in the NeuroPilot chroot (made by make-npu-root.py) with a
# private minimal /dev, /proc and /sys, like begonia-vpud.sh does for vpud.
# Android log (liblog -> /dev/socket/logdw) goes to stdout through logdw.py
# with priority NPU_LOG (V D I W E F, default W).
# usage: npu-run.sh ROOT PROGRAM [ARGS...]   (as root)
R=$1; shift
exec unshare -m --propagation private sh -c '
R=$1; shift
mount -t tmpfs -o mode=755,size=1m npudev "$R/dev"
for n in null zero urandom random ion vpu; do
	[ -c /dev/$n ] && cp -a /dev/$n "$R/dev/$n"
done
mkdir -p "$R/dev/socket"
mount -t proc proc "$R/proc"
mount --bind /sys "$R/sys"
python3 -u /usr/lib/begonia-gps/logdw.py "$R" "${NPU_LOG:-W}" &
L=$!
sleep 1
chroot "$R" "$@"
rc=$?
sleep 0.3
kill $L
exit $rc' sh "$R" "$@"
