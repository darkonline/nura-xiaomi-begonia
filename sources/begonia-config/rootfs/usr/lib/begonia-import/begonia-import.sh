#!/bin/sh
# begonia-import: copy this phone's own radio calibration (NVRAM) from its
# Android partitions, once, before Wi-Fi/Bluetooth/modem start.
#
# Every phone has its own NVRAM: Wi-Fi/Bluetooth calibration and MAC addresses,
# the modem's calibration and IMEI. It is never shipped in the image: it is read
# here from the partitions MIUI left on the phone (nvdata, protect1/2, nvcfg,
# vendor, system), with debugfs, which opens them read-only. Nothing is written
# to those partitions. The copies go to /var/lib (root only).
#   /var/lib/begonia-wifi/nvram-WIFI, nvram-BT_Addr   <- nvdata /APCFG/APRDEB
#   /var/lib/begonia-modem/fs/<drive>                 <- the modem's file drives
#     Z nvdata/md, V nvdata/md_cmn, X protect1/md, Y protect2/md,
#     T vendor/etc/mdota (S, Q, R, U, W: empty)
#   /var/lib/begonia-modem/props/*.prop               <- build.prop files
#   /var/lib/begonia-gps/nvdata/APCFG/...             <- nvdata GPS file, FILE_VER
#   /var/lib/begonia-fp/fpc-ta.elf                    <- vendor /thh/ta (FPC fingerprint TA)
# and sets up the GNSS chroot /var/lib/begonia-gps/root and the video decoder
# chroot /var/lib/begonia-vpud/root from the packaged templates
# (/usr/share/begonia-{gps,vpud}/root, begonia-support-firmware).
# Usage: begonia-import.sh [--force] [DEST]   (DEST: test root, default /)
set -eu
FORCE=0; [ "${1:-}" = --force ] && { FORCE=1; shift; }
D=${1:-}
W=$D/var/lib/begonia-wifi; M=$D/var/lib/begonia-modem; G=$D/var/lib/begonia-gps

part() { p=/dev/disk/by-partlabel/$1; [ -e "$p" ] && readlink -f "$p" || return 1; }
dump() {	# dump <partition> <path> <file>
	debugfs -R "dump $2 $3" "$(part "$1")" >/dev/null 2>&1 && [ -s "$3" ]
}
rdump() {	# rdump <partition> <dir> <destination dir>: the directory's contents
	t=$(mktemp -d)
	debugfs -R "rdump $2 $t" "$(part "$1")" >/dev/null 2>&1 || { rm -rf "$t"; return 1; }
	b=$(basename "$2"); [ -d "$t/$b" ] || { rm -rf "$t"; return 1; }
	mkdir -p "$3"; cp -a "$t/$b/." "$3/"; rm -rf "$t"
}

umask 077
if [ $FORCE = 1 ] || [ ! -s "$W/nvram-WIFI" ]; then
	mkdir -p "$W"
	dump nvdata /APCFG/APRDEB/WIFI "$W/nvram-WIFI" && echo "Wi-Fi calibration imported" ||
		echo "no Wi-Fi calibration in nvdata (Wi-Fi will not start)"
	dump nvdata /APCFG/APRDEB/BT_Addr "$W/nvram-BT_Addr" && echo "Bluetooth address imported" ||
		echo "no Bluetooth address in nvdata"
fi
if [ $FORCE = 1 ] || [ ! -d "$M/fs/Z" ]; then
	mkdir -p "$M/fs" "$M/props"
	for x in "Z nvdata /md" "V nvdata /md_cmn" "X protect1 /md" "Y protect2 /md" "T vendor /etc/mdota"; do
		set -- $x
		rdump "$2" "$3" "$M/fs/$1" && echo "modem drive $1 imported ($2 $3)" ||
			echo "modem drive $1: nothing in $2 $3"
	done
	for x in Q R S U W; do mkdir -p "$M/fs/$x"; done
	mkdir -p "$M/fs/S/mdota"
	dump vendor /default.prop "$M/props/default.prop" || true
	dump vendor /build.prop "$M/props/vendor.prop" || true
	dump vendor /odm/etc/build.prop "$M/props/odm.prop" || true
	dump system /system/build.prop "$M/props/system.prop" || true
	chmod 755 "$M/props"; chmod 644 "$M"/props/*.prop 2>/dev/null || true
	echo "modem NVRAM imported"
fi
if [ $FORCE = 1 ] || [ ! -s "$G/nvdata/APCFG/APRDEB/GPS" ]; then
	mkdir -p "$G/nvdata/APCFG/APRDEB" "$G/nvdata/APCFG/APRDCL"
	dump nvdata /APCFG/APRDEB/GPS "$G/nvdata/APCFG/APRDEB/GPS" && echo "GPS NVRAM imported" ||
		echo "no GPS NVRAM in nvdata"
	dump nvdata /APCFG/APRDCL/FILE_VER "$G/nvdata/APCFG/APRDCL/FILE_VER" || true
	chmod -R go+rX "$G/nvdata"; chmod 600 "$G/nvdata/APCFG/APRDEB/GPS" 2>/dev/null || true
fi
if [ ! -x "$G/root/vendor/bin/mnld" ] && [ -d "$D/usr/share/begonia-gps/root" ]; then
	umask 022; mkdir -p "$G/root"
	cp -a "$D/usr/share/begonia-gps/root/." "$G/root/"
	mkdir -p "$G/root/dev" "$G/root/proc" "$G/root/sys"
	echo "GNSS chroot set up"
fi
V=$D/var/lib/begonia-vpud
if [ ! -x "$V/root/vendor/bin/vpud" ] && [ -d "$D/usr/share/begonia-vpud/root" ]; then
	umask 022; mkdir -p "$V/root"
	cp -a "$D/usr/share/begonia-vpud/root/." "$V/root/"
	mkdir -p "$V/root/dev" "$V/root/proc" "$V/root/sys" "$V/root/data/vendor" "$V/root/tmp"
	echo "video decoder chroot set up"
fi
# Fingerprint: the stock FPC trusted application (FPC1511 sensor SDK), run by
# fpcd as a normal process. Not shipped: read from this phone's vendor.
F=$D/var/lib/begonia-fp
if [ $FORCE = 1 ] || [ ! -s "$F/fpc-ta.elf" ]; then
	umask 077; mkdir -p "$F"
	dump vendor /thh/ta/7778c03fc30c4dd0a319ea29643d4d4b.ta "$F/fpc-ta.elf" &&
		echo "fingerprint TA imported" || echo "no FPC TA in vendor (fingerprint will not start)"
fi
