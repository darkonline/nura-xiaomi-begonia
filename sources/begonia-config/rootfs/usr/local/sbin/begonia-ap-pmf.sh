#!/bin/sh
# Wi-Fi access point profiles (802-11-wireless.mode=ap) get PMF disabled unless
# set explicitly: the gen4m soft AP with PMF "optional" (NetworkManager's default
# resolves to it) did not let an iPhone connect (16.12.2026). Client profiles are
# not touched (WPA3 networks need PMF). Run by begonia-ap-pmf.path when a
# NetworkManager profile file changes, e.g. when Plasma creates a new hotspot.
nmcli -t -f UUID,TYPE c show | while IFS=: read -r uuid type; do
	[ "$type" = 802-11-wireless ] || continue
	[ "$(nmcli -g 802-11-wireless.mode c show "$uuid")" = ap ] || continue
	[ "$(nmcli -g 802-11-wireless-security.key-mgmt c show "$uuid")" = wpa-psk ] || continue
	[ "$(nmcli -g 802-11-wireless-security.pmf c show "$uuid")" = 0 ] || continue
	nmcli c modify "$uuid" 802-11-wireless-security.pmf disable &&
		echo "begonia-ap-pmf: PMF disabled on access point profile $uuid"
done
exit 0
