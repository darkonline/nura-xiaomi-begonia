#!/bin/sh
# begonia modem helper: load modules, prepare the modem for ModemManager
D=/usr/lib/begonia-modem
P=/sys/module/ccci/parameters
# The modules come with the kernel package since r31 (wwan in-tree, ccci in
# /lib/modules/*/extra); the copies in $D are used only by older kernels.
ld() {
	[ -d "/sys/module/$1" ] && return 0
	if modinfo -n "$1" >/dev/null 2>&1; then modprobe "$1"; else insmod "$D/$1.ko"; fi
}
at() { "$D/at_chat" /dev/ttyC0 "${T:-5}" "$@"; }

case "$1" in
load)
	ld wwan || exit 1
	ld ccci || exit 1
	for i in $(seq 1 50); do
		[ -c /dev/ccci_fs ] && [ -c /dev/ccci_rpc ] && [ -c /dev/ccci_monitor ] && exit 0
		sleep 0.1
	done
	echo "ccci device nodes did not appear" >&2
	exit 1
	;;
init)
	# Radio off, SIM on (CFUN=4) before ModemManager sees the modem: no
	# attach and no packet data happen by themselves. The modem firmware
	# crashes on AT+CLCK="PF",2 (sent by ModemManager) while the SIM is
	# still powered down.
	# The network mode (AT+ERAT: 2G/3G/4G) is not set here: the modem keeps
	# it in its own NVRAM, and it is chosen in the settings (ModemManager
	# plugin mtk-ccci r3). An AT+ERAT here did not even take effect this
	# early (16.12.2026: 3G-only survived a restart with AT+ERAT=2,0 here).
	# ccci_mdinit (the main process) exits on a modem exception: give up
	# then, systemd restarts the service (it waited out TimeoutStartSec,
	# 90 s, after an exception right after a restart, 24.12.2026)
	alive() { [ -z "$MAINPID" ] || kill -0 "$MAINPID" 2>/dev/null; }
	at ATE0 'AT+CMEE=1' 'AT+CFUN=4' >/dev/null
	for i in $(seq 1 30); do
		alive || { echo "begonia-modem: modem gone during init" >&2; exit 1; }
		at 'AT+CPIN?' | grep -q '+CPIN:' && break
		sleep 1
	done
	alive || exit 1
	at 'AT+CPIN?' 'AT+ERAT?' | grep '^+' | sed 's/^/begonia-modem: /'
	# Packet data gates of the modem itself, set by the stock RIL: without
	# them AT+CGACT fails at once with +CME ERROR: 5745 (no network request).
	# ECNCFG=<data on>,<data roaming>; EDALLOW=1: data on this SIM. Whether
	# to connect (and in roaming) is ModemManager/NetworkManager's decision.
	# Do not send AT+EDALLOW? (the read form left the modem answering
	# +CME ERROR: 57 to SIM/network queries until a restart).
	at 'AT+ECNCFG=1,1' 'AT+EDALLOW=1' | grep -E 'ERROR' | sed 's/^/begonia-modem: data gates: /'
	echo 1 > "$P/wwan_at"
	# ModemManager takes the modem only with its AT port and the ccmni data
	# ports together. The ccmni exist from the module load on, wwan0at0
	# only from here: a ModemManager that probed the device before (a modem
	# restart) would keep it without the AT port. At boot ModemManager
	# starts after this service and is not running yet.
	systemctl --no-block try-restart ModemManager.service
	;;
*)
	echo "usage: $0 load|init" >&2
	exit 2
	;;
esac
