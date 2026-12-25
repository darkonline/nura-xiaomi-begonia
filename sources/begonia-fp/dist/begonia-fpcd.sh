#!/bin/sh
# Prepare the FPC1511 fingerprint sensor (SPI0, spidev with a 256 KB buffer)
# and start fpcd with the stock FPC trusted application imported from this
# phone's vendor partition by begonia-import (/var/lib/begonia-fp/fpc-ta.elf).
set -eu
TA=/var/lib/begonia-fp/fpc-ta.elf
[ -s "$TA" ] || { echo "no $TA (begonia-import copies it from vendor)"; exit 1; }
dev=/sys/bus/spi/devices/spi0.0
[ -e "$dev" ] || { echo "no SPI0 fingerprint node (kernel before r99)"; exit 1; }
if [ ! -e /dev/spidev0.0 ]; then
	modprobe spidev bufsiz=262144
	echo spidev > "$dev/driver_override"
	[ -e "$dev/driver" ] || echo spi0.0 > /sys/bus/spi/drivers/spidev/bind
	for i in 1 2 3 4 5 6 7 8 9 10; do [ -e /dev/spidev0.0 ] && break; sleep 0.2; done
fi
b=$(cat /sys/module/spidev/parameters/bufsiz)
[ "$b" -ge 69632 ] || { echo "spidev bufsiz $b too small (needs options spidev bufsiz=262144)"; exit 1; }
exec /usr/lib/begonia-fp/fpcd -t "$TA" -s /var/lib/begonia-fp -l /run/begonia-fpcd.sock
