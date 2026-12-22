#!/bin/sh
# Grow the root filesystem to its whole partition, online, once. The pmOS
# initramfs grows the partition on the first boot, but its offline resize2fs
# can refuse ("run e2fsck -f first", seen on begonia 11.12.2026) and leave a
# ~5 GB root on a 50 GB partition. An online resize2fs needs no fsck.
set -eu
dev=$(findmnt -no SOURCE /)
[ -b "$dev" ] || exit 0
part=$(blockdev --getsize64 "$dev")
fs=$(stat -f -c "%b * %S" / | xargs expr)
# leave it if the filesystem already fills >= 95 % of the partition
[ $((fs * 100 / part)) -ge 95 ] && exit 0
echo "growing $dev: filesystem $fs of $part bytes"
resize2fs "$dev"
