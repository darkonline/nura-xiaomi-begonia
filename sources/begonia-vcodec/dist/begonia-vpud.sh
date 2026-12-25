#!/bin/sh
# Start the stock MediaTek video daemon vpud (32-bit Android binaries from the
# user's backup, chroot made by make-vpud-root.sh) for the hardware video
# decoder /dev/video* (mtk-vcodec-dec): private minimal /dev, Android log
# (warnings and errors only) to the journal.
set -e
R=/var/lib/begonia-vpud/root
modprobe mtk_vcu
modprobe mtk-vcodec-dec
modprobe begonia_ion
mountpoint -q $R/dev || mount -t tmpfs -o mode=755,size=1m vpuddev $R/dev
mkdir -p $R/dev/socket
for n in null zero urandom random vcu ion; do
	rm -f $R/dev/$n
	[ -c /dev/$n ] && cp -a /dev/$n $R/dev/$n
done
mountpoint -q $R/proc || mount -t proc proc $R/proc
mountpoint -q $R/sys || mount --bind /sys $R/sys
# the vendor libraries want the stock device-tree model
printf 'MT6785\0' > $R/model
python3 /usr/lib/begonia-gps/logdw.py $R W &
sleep 1
exec unshare -m --propagation private sh -c "mount --bind $R/model $R/sys/firmware/devicetree/base/model && exec env LD_PRELOAD=libpropshim.so chroot $R /vendor/bin/vpud -f"
