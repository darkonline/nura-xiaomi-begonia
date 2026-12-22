#!/bin/sh
# start stock mnld in the chroot (test); private minimal /dev; logs -> /var/tmp/gps-logd.txt
R=/var/lib/begonia-gps/root
mountpoint -q $R/dev || mount -t tmpfs -o mode=755,size=1m gpsdev $R/dev
mkdir -p $R/dev/socket
modprobe gps_drv
for n in null zero urandom random stpgps gps_emi ttygserial; do
	[ -c /dev/$n ] && [ ! -e $R/dev/$n ] && cp -a /dev/$n $R/dev/$n
done
mkdir -p $R/mnt/vendor/nvdata; mountpoint -q $R/mnt/vendor/nvdata || mount --bind /var/lib/begonia-gps/nvdata $R/mnt/vendor/nvdata
mountpoint -q $R/proc || mount -t proc proc $R/proc
mountpoint -q $R/sys || mount --bind /sys $R/sys
python3 /var/lib/begonia-gps/logdw.py $R > /var/tmp/gps-logd.txt 2>&1 &
sleep 1
exec env LD_PRELOAD=libpropshim.so chroot $R /vendor/bin/mnld
