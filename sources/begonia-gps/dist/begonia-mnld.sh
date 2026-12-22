#!/bin/sh
# Start the stock MediaTek GNSS daemon mnld in its chroot (32-bit Android
# binaries from the user's backup, made by make-root.sh): private minimal
# /dev, NVRAM GPS file bound from /var/lib/begonia-gps/nvdata, Android log
# (warnings and errors only) to the journal.
set -e
R=/var/lib/begonia-gps/root
L=/usr/lib/begonia-gps
modprobe gps_drv
mountpoint -q $R/dev || mount -t tmpfs -o mode=755,size=1m gpsdev $R/dev
mkdir -p $R/dev/socket
for n in null zero urandom random stpgps gps_emi ttygserial; do
	[ -c /dev/$n ] && [ ! -e $R/dev/$n ] && cp -a /dev/$n $R/dev/$n
done
mkdir -p $R/mnt/vendor/nvdata
mountpoint -q $R/mnt/vendor/nvdata ||
	mount --bind /var/lib/begonia-gps/nvdata $R/mnt/vendor/nvdata
mountpoint -q $R/proc || mount -t proc proc $R/proc
mountpoint -q $R/sys || mount --bind /sys $R/sys
python3 $L/logdw.py $R W &
sleep 1
exec env LD_PRELOAD=libpropshim.so chroot $R /vendor/bin/mnld
