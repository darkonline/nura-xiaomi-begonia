#!/bin/sh
# begonia-apn: LTE attach APN (initial EPS bearer, PDP context 1) for a new SIM.
# Without an APN there the modem keeps searching for LTE and never falls back
# to 3G (23.12.2026); ModemManager/NetworkManager do not fill it in by
# themselves. Once per SIM (sha256 of the ICCID in $DONE): the APN with usage
# "internet" from mobile-broadband-provider-info for the SIM's MCC/MNC; a
# provider of the same country whose name matches the SIM's service provider
# name wins (MVNOs: a Yota SIM reports MegaFon's 250 02, Yota is 250 11).
# Not a data connection: nothing is sent or charged; only the APN is stored.
# Usage: begonia-apn.sh [--dry-run] [--force]
DONE=/var/lib/begonia-modem/apn-done
DB=/usr/share/mobile-broadband-provider-info/serviceproviders.xml
dry=0; force=0
for a; do case "$a" in --dry-run) dry=1 ;; --force) force=1 ;; esac; done

kv=$(mmcli -i any --output-keyvalue 2>/dev/null) || exit 0
val() { echo "$kv" | awk -F' *: ' -v k="sim.properties.$1" '$1 == k { print $2; exit }'; }
iccid=$(val iccid); code=$(val operator-code); spn=$(val operator-name)
[ -n "$iccid" ] && [ "$iccid" != -- ] && [ -n "$code" ] && [ "$code" != -- ] || exit 0
id=$(printf %s "$iccid" | sha256sum | cut -c1-16)
[ "$force" = 0 ] && grep -qx "$id" "$DONE" 2>/dev/null && exit 0

apn=$(python3 - "$DB" "$code" "$spn" <<'PY'
import sys, xml.etree.ElementTree as ET
db, code, spn = sys.argv[1], sys.argv[2], sys.argv[3].strip().lower()
mcc, mnc = code[:3], code[3:]
def internet_apn(p):
    for a in p.iter("apn"):
        if any(u.get("type") == "internet" for u in a.findall("usage")):
            return a.get("value")
by_code, by_name = None, None
for c in ET.parse(db).getroot():
    for p in c.iter("provider"):
        nets = [(n.get("mcc"), n.get("mnc")) for n in p.iter("network-id")]
        names = [n.text.strip().lower() for n in p.findall("name") if n.text]
        a = internet_apn(p)
        if not a:
            continue
        if (mcc, mnc) in nets and by_code is None:
            by_code = a
        if spn and spn != "--" and any(m == mcc for m, _ in nets) and spn in names and by_name is None:
            by_name = a
print(by_name or by_code or "")
PY
)
if [ -z "$apn" ]; then
	echo "no APN known for $code ($spn)"; exit 0
fi
echo "SIM $code ($spn): APN $apn"
[ "$dry" = 1 ] && exit 0
if mmcli -m any --3gpp-set-initial-eps-bearer-settings="apn=$apn,ip-type=ipv4v6" >/dev/null; then
	mkdir -p "${DONE%/*}"; echo "$id" >> "$DONE"; echo "set"
else
	echo "setting the APN failed" >&2; exit 1
fi
