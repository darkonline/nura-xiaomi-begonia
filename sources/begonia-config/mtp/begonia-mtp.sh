#!/bin/sh
# MTP for begonia: add a FunctionFS function "ffs.mtp" to the pmOS USB
# gadget g1 (which already carries the NCM network), run umtprd on it.
#   prepare  unbind the UDC, add ffs.mtp to configs/c.1, mount FunctionFS
#   bind     wait until umtprd has written its descriptors, bind the UDC
#   cleanup  unbind, remove ffs.mtp, bind again (NCM alone)
#   watch    (begonia-mtp-udc.service) when the UDC has stayed unbound for
#            2 s while umtprd's endpoints exist, bind it again.  FunctionFS
#            unbinds the whole gadget whenever umtprd reopens ep0
#            (loop_on_disconnect): after every cable unplug and after pmOS
#            50-tethering.sh "reactivates" the gadget on usb0 up.  Nobody
#            bound it back and USB stayed dead (17.12.2026).  inotify does
#            not work here: the ep files are not re-created on reopen.
G=/sys/kernel/config/usb_gadget/g1
F=$G/functions/ffs.mtp
M=/dev/ffs-mtp
udc() { ls /sys/class/udc | head -1; }
unbind() { [ -n "$(cat $G/UDC 2>/dev/null)" ] && echo "" > $G/UDC; true; }
case "$1" in
prepare)
	[ -d $G ] || { echo "no gadget g1" >&2; exit 1; }
	modprobe usb_f_fs || exit 1
	unbind
	[ -d $F ] || mkdir $F || exit 1
	[ -e $G/configs/c.1/ffs.mtp ] || ln -s $F $G/configs/c.1/ffs.mtp || exit 1
	mkdir -p $M
	mountpoint -q $M || mount -t functionfs mtp $M || exit 1
	;;
bind)
	# umtprd writes the descriptors to ep0, then FunctionFS creates ep1..3
	for i in $(seq 100); do [ -e $M/ep1 ] && break; sleep 0.1; done
	[ -e $M/ep1 ] || { echo "umtprd not ready" >&2; exit 1; }
	echo "$(udc)" > $G/UDC
	;;
cleanup)
	unbind
	rm -f $G/configs/c.1/ffs.mtp
	mountpoint -q $M && umount $M
	[ -d $F ] && rmdir $F
	echo "$(udc)" > $G/UDC
	true
	;;
watch)
	n=0
	while sleep 1; do
		if [ -z "$(cat $G/UDC 2>/dev/null)" ] && [ -e $M/ep1 ]; then
			n=$((n + 1))
			[ $n -ge 2 ] || continue
			echo "$(udc)" > $G/UDC 2>/dev/null &&
				logger -t begonia-mtp "UDC rebound after FunctionFS reinit"
		fi
		n=0
	done
	;;
*)
	echo "usage: $0 prepare|bind|cleanup|watch" >&2; exit 2 ;;
esac
