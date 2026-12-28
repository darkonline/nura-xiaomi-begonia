#!/bin/sh
# Put the NeuroPilot chroot on the phone: /var/lib/begonia-npu/root with the
# stock NN libraries from the user's backup (make-npu-root.py - blobs, never in
# git, never published) and our helpers (build.sh) in /system/bin and
# /system/lib64.  The runner /usr/bin/begonia-npu comes with
# begonia-config/deploy.sh.
# usage: install.sh [user@host]    (default: phone)
set -e
H=${1:-phone}
HERE=$(cd "$(dirname "$0")" && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
python3 -I "$HERE/make-npu-root.py" "$T/root" > "$T/libs.txt"
if grep -q MISSING "$T/libs.txt"; then
	grep MISSING "$T/libs.txt"
	exit 1
fi
sh "$HERE/build.sh" "$T/bin" >/dev/null
install -m755 "$T/bin/neuron_probe" "$T/bin/neuron_bench" "$T/bin/tflite_run" "$T/root/system/bin/"
install -m644 "$T/bin/libnpushim.so" "$T/root/system/lib64/"
mkdir -p "$T/root/work"
echo "chroot: $(du -sh "$T/root" | cut -f1), $(wc -l < "$T/libs.txt") libraries"
tar -C "$T/root" -cf - . | ssh "$H" 'set -e
	R=/var/lib/begonia-npu/root
	sudo rm -rf $R.new
	sudo mkdir -p $R.new
	sudo tar -xf - -C $R.new
	sudo rm -rf $R.old
	[ -d $R ] && sudo mv $R $R.old
	sudo mv $R.new $R
	sudo rm -rf $R.old
	echo "installed in $R"'
