#!/bin/sh
# Build the chroot for the stock 32-bit video daemon vpud (bionic linker, the
# library closure from root-work/closure.txt) from the user's backup images.
# Output contains proprietary blobs: NOT for git.
# usage: make-vpud-root.sh <out>
set -e
O=$1; W=$(dirname "$0")/root-work
BK=$HOME/begonia-backup/user
rm -rf "$O"; mkdir -p "$O/system/bin" "$O/system/lib" "$O/vendor/bin" "$O/vendor/lib/hw" \
  "$O/vendor/etc" "$O/dev" "$O/proc" "$O/sys" "$O/data/vendor" "$O/tmp"
debugfs -R "dump /system/bin/bootstrap/linker $O/system/bin/linker" "$BK/system.bin" >/dev/null 2>&1
chmod 755 "$O/system/bin/linker"
for f in $(grep -v MISSING "$W/closure.txt"); do
  case $f in
    ven/bin/*) cp "$W/$f" "$O/vendor/bin/" ;;
    ven/lib/hw/*) cp "$W/$f" "$O/vendor/lib/hw/" ;;
    ven/lib/*) cp "$W/$f" "$O/vendor/lib/" ;;
    *) cp "$W/$f" "$O/system/lib/" ;;
  esac
done
chmod 755 "$O/vendor/bin/vpud"
# begonia-vpud.sh preloads the property shim (same one as the GNSS chroot;
# built from begonia-gps/propshim/propshim.c)
PS=${PROPSHIM:-$HOME/src/begonia-gps/propshim/libpropshim.so}
[ -s "$PS" ] || { echo "no $PS" >&2; exit 1; }
cp "$PS" "$O/system/lib/libpropshim.so"
ln -s /vendor "$O/system/vendor"
du -sh "$O"
