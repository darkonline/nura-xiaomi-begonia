#!/bin/sh
# begonia (MT6785) Wi-Fi bring-up, called from begonia-wmt/begonia-wifi units
D=/usr/lib/begonia-wifi
# The modules come with the kernel package since r31 (/lib/modules/*/extra);
# the copies in $D are used only by kernels that do not know them.
ld() {
	grep -q "^$1 " /proc/modules && return 0
	if modinfo -n "$1" >/dev/null 2>&1; then modprobe "$1"; else insmod "$D/$1.ko"; fi
}
case "$1" in
prepare)
	modprobe cfg80211 || exit 1
	for m in btif_drv connadp wmt_drv; do
		ld $m || exit 1
	done
	[ -e /dev/stpwmt ] || $D/wmt_tool loader || exit 1
	# FM receiver (MT6631 over WMT): only /dev/fm until a program opens it;
	# not needed for Wi-Fi, so a missing module is no error
	modinfo -n fmradio_drv >/dev/null 2>&1 && modprobe fmradio_drv
	true
	;;
wifi-on)
	for m in wmt_chrdev_wifi wlan_drv_gen4m_6785; do
		ld $m || exit 1
	done
	$D/wmt_tool wifi-nvram /var/lib/begonia-wifi/nvram-WIFI || exit 1
	$D/wmt_tool wifi on
	;;
wifi-off)
	$D/wmt_tool wifi off
	;;
bt-prepare)
	modprobe bluetooth || exit 1
	for m in hci_vhci bt_drv_6785; do
		ld $m || exit 1
	done
	;;
*)
	echo "usage: $0 prepare|wifi-on|wifi-off|bt-prepare" >&2
	exit 2
	;;
esac
