#!/bin/sh
# Wi-Fi regulatory domain from the country of the cellular network:
# MCC 283 -> AM (Armenia), 250 -> RU (Russia).  Without a network: the
# last country seen, else by time zone.  The user lives in both countries
# (17.12.2026).
#
# Only with the gen4m that applies the regdomain from a work item
# (begonia-wifi, 17.12.2026): the older one deadlocks rtnl on "iw reg set"
# (the whole network stack hung, even reboot).  It is recognised by its
# symbol kalCancelDeferredRegd.
S=/var/lib/begonia-wifi/regdom
grep -q " kalCancelDeferredRegd" /proc/kallsyms || exit 0

cc=
mcc=$(mmcli -m any -K 2>/dev/null |
	sed -n 's/^modem\.3gpp\.operator-code *: *\([0-9]\{3\}\).*/\1/p')
case "$mcc" in
283) cc=AM ;;
250) cc=RU ;;
esac
if [ -n "$cc" ]; then
	[ "$(cat $S 2>/dev/null)" = "$cc" ] || echo "$cc" > $S
elif [ -s $S ]; then
	cc=$(cat $S)
else
	case "$(readlink /etc/localtime)" in
	*/Asia/Yerevan) cc=AM ;;
	*/Europe/Kaliningrad|*/Europe/Moscow|*/Europe/Kirov|*/Europe/Volgograd|\
	*/Europe/Samara|*/Europe/Ulyanovsk|*/Europe/Saratov|*/Europe/Astrakhan|\
	*/Asia/Yekaterinburg|*/Asia/Omsk|*/Asia/Novosibirsk|*/Asia/Barnaul|\
	*/Asia/Tomsk|*/Asia/Novokuznetsk|*/Asia/Krasnoyarsk|*/Asia/Irkutsk|\
	*/Asia/Chita|*/Asia/Yakutsk|*/Asia/Khandyga|*/Asia/Vladivostok|\
	*/Asia/Ust-Nera|*/Asia/Magadan|*/Asia/Sakhalin|*/Asia/Srednekolymsk|\
	*/Asia/Kamchatka|*/Asia/Anadyr) cc=RU ;;
	esac
fi
[ -n "$cc" ] || exit 0

cur=$(iw reg get | sed -n 's/^country \([A-Z0-9][A-Z0-9]\):.*/\1/p' | head -1)
[ "$cur" = "$cc" ] && exit 0
iw reg set "$cc" &&
	logger -t begonia-regdom "Wi-Fi region ${cur:-?} -> $cc (MCC ${mcc:-none})"
