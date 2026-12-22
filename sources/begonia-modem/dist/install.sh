#!/bin/sh
# run on the phone as root from a directory holding the built files
set -e
D=/usr/lib/begonia-modem
mkdir -p $D
for f in md_fsd md_rpcd ccci_mdinit at_chat begonia-modem.sh; do
	install -m 0755 "$f" $D/
done
# kernels before r31 only: since r31 ccci/wwan come with the kernel package
for f in ccci.ko wwan.ko; do
	[ ! -f "$f" ] || install -m 0644 "$f" $D/
done
for u in begonia-modem-load.service begonia-modem-fsd.service begonia-modem-rpcd.service begonia-modem.service; do
	install -m 0644 "$u" /etc/systemd/system/
done
[ -d /var/lib/begonia-modem/fs/Z ] || echo "WARNING: modem NVRAM copy missing in /var/lib/begonia-modem/fs" >&2
install -D -m 0644 ModemManager.service.d/50-begonia-modem.conf /etc/systemd/system/ModemManager.service.d/50-begonia-modem.conf
systemctl daemon-reload
