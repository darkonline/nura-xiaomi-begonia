#!/bin/sh
# begonia Wi-Fi bring-up (test): run as root via systemd-run
set -x
D=/var/tmp/wifi
cd $D || exit 1
echo -n $D/fw > /sys/module/firmware_class/parameters/path
modprobe cfg80211 || exit 1
for m in btif_drv connadp wmt_drv; do
	grep -q "^$m " /proc/modules || insmod $D/$m.ko || exit 1
done
[ -e /dev/stpwmt ] || $D/wmt_tool loader || exit 1
systemctl is-active -q wmt-launcher || \
	systemd-run --unit=wmt-launcher --collect $D/wmt_tool launcher $D/fw
sleep 1
grep -q "^wmt_chrdev_wifi " /proc/modules || insmod $D/wmt_chrdev_wifi.ko || exit 1
grep -q "^wlan_drv_gen4m_6785 " /proc/modules || insmod $D/wlan_drv_gen4m_6785.ko || exit 1
$D/wmt_tool wifi-nvram $D/nvram-WIFI || exit 1
$D/wmt_tool wifi on
