#!/bin/sh
# Build the GNSS chroot (stock 32-bit bionic linker, libs closure, mnld, configs)
# from the user's backup images. Output: <out>/ (NOT for git: proprietary blobs).
# usage: make-root.sh <scratch-dir-with-dumps> <out>
set -e
S=$1; O=$2
BK=$HOME/begonia-backup/user
rm -rf "$O"; mkdir -p "$O/system/bin" "$O/system/lib" "$O/vendor/bin" "$O/vendor/lib/hw" "$O/vendor/etc" \
  "$O/dev" "$O/proc" "$O/sys" "$O/data/vendor/gps" "$O/data/vendor/log/gps" "$O/data/agps_supl" "$O/tmp"
debugfs -R "dump /system/bin/bootstrap/linker $O/system/bin/linker" "$BK/system.bin" >/dev/null 2>&1
chmod 755 "$O/system/bin/linker"
for f in $(grep -v MISSING "$S/closure.txt"); do
  case $f in
    vendor/bin/*) cp "$S/$f" "$O/vendor/bin/" ;;
    ven/lib/hw/*) cp "$S/$f" "$O/vendor/lib/hw/" ;;
    ven/lib/*) cp "$S/$f" "$O/vendor/lib/" ;;
    *) cp "$S/$f" "$O/system/lib/" ;;
  esac
done
chmod 755 "$O/vendor/bin/mnld"
debugfs -R "dump /etc/MNL_Config.xml $O/vendor/etc/MNL_Config.xml" "$BK/vendor.bin" >/dev/null 2>&1
mkdir -p "$O/vendor/etc/gnss"; debugfs -R "rdump /etc/gnss $O/vendor/etc" "$BK/vendor.bin" >/dev/null 2>&1
ln -s /vendor "$O/system/vendor"
echo done; du -sh "$O"
# fstab for libnvram (ReadDefaultFstab via ro.hardware=mt6785)
debugfs -R "dump /etc/fstab.mt6785 $O/vendor/etc/fstab.mt6785" "$BK/vendor.bin" >/dev/null 2>&1
mkdir -p "$O/mnt/vendor/nvdata" "$O/mnt/vendor/nvcfg"
# NVRAM GPS file: private, installed on the phone from the backup copy into
# /var/lib/begonia-gps/nvdata (bound read-only to /mnt/vendor/nvdata), never into git
