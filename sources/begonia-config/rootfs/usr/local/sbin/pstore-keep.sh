#!/bin/sh
# Keep every pstore harvest: systemd-pstore overwrites same-named records
# (console-ramoops-0, dmesg-ramoops-N) on each boot.
#
# After a watchdog-type crash MTK LK writes a KEDUMP (magic 0xaee0dead) to
# the expdb partition and, as long as it stays there, restores that stale
# pstore snapshot into RAM on every boot (stock Android's aee consumed it).
# Archive it and clear the header so the next boots keep their own logs.
SRC=/var/lib/systemd/pstore
DST=/var/lib/pstore-archive
EXPDB=/dev/disk/by-partlabel/expdb
d=$DST/$(date +%Y%m%d-%H%M%S)
kedump=0
[ -e $EXPDB ] && [ "$(head -c 4 $EXPDB | od -An -tx1 | tr -d ' ')" = "addee0ae" ] && kedump=1
[ -n "$(ls -A $SRC 2>/dev/null)" ] || [ $kedump = 1 ] || exit 0
mkdir -p "$d"
[ -n "$(ls -A $SRC 2>/dev/null)" ] && mv $SRC/* "$d"/
if [ $kedump = 1 ]; then
	head -c 4194304 $EXPDB > "$d"/expdb-kedump.bin
	dd if=/dev/zero of=$EXPDB bs=4096 count=2 conv=fsync 2>/dev/null
fi
uname -v > "$d"/kernel
tr ' ' '\n' < /proc/cmdline | grep bootreason >> "$d"/kernel
# keep the 30 newest
ls -1d $DST/2* | head -n -30 | xargs -r rm -rf
