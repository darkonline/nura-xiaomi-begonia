#!/bin/sh
# run on the phone as root from a directory holding these files + modules + firmware
set -e
S=$(cd "$(dirname "$0")" && pwd)
install -d -m 755 /usr/lib/begonia-wifi /var/lib/begonia-wifi
# kernels before r31 only: since r31 the modules come with the kernel package
for k in btif_drv connadp wmt_drv wmt_chrdev_wifi wlan_drv_gen4m_6785 hci_vhci bt_drv_6785; do
	[ ! -f $S/$k.ko ] || install -m 644 $S/$k.ko /usr/lib/begonia-wifi/
done
install -m 755 $S/wmt_tool $S/bt_bridge $S/begonia-wifi.sh /usr/lib/begonia-wifi/
install -m 644 $S/fw/* /lib/firmware/
[ -f /var/lib/begonia-wifi/nvram-WIFI ] || install -m 600 $S/nvram-WIFI /var/lib/begonia-wifi/nvram-WIFI
[ -f /var/lib/begonia-wifi/nvram-BT_Addr ] || install -m 600 $S/nvram-BT_Addr /var/lib/begonia-wifi/nvram-BT_Addr
install -m 644 $S/begonia-wmt.service $S/begonia-wifi.service $S/begonia-bt.service /etc/systemd/system/
install -m 755 $S/50-begonia-wifi-powersave /etc/NetworkManager/dispatcher.d/
apk add -q iw bluez || true
systemctl daemon-reload
systemctl enable begonia-wmt.service begonia-wifi.service begonia-bt.service bluetooth.service
