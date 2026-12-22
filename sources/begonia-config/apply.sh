#!/bin/sh
# Runs on the phone as root from the staged tree: apply.sh <stage dir> check|apply
# Installs files that differ, never overwrites /var/lib (live data, e.g. the
# modem writes its NVRAM), enables the units, masks plymouth-start.
S=${1:?stage}; MODE=${2:?check|apply}
R=$S/rootfs
n=0
say() { echo "$*"; n=$((n + 1)); }

cd "$R" || exit 1
find . \( -type f -o -type l \) | sort | while read -r f; do
	d=/${f#./}
	case "$d" in
	/var/lib/*)
		[ -e "$d" ] && continue
		say "MISSING (private data, installed only if absent) $d"
		[ "$MODE" = apply ] && install -D -m 600 "$f" "$d"
		continue ;;
	esac
	if [ -L "$f" ]; then
		[ -L "$d" ] && [ "$(readlink "$d")" = "$(readlink "$f")" ] && continue
		say "LINK $d -> $(readlink "$f")"
		[ "$MODE" = apply ] && { mkdir -p "$(dirname "$d")"; ln -sfn "$(readlink "$f")" "$d"; }
		continue
	fi
	m=$(stat -c %a "$f")
	if [ -f "$d" ] && cmp -s "$f" "$d"; then
		[ "$(stat -c %a "$d")" = "$m" ] && continue
		say "MODE $d $(stat -c %a "$d") -> $m"
	elif [ -e "$d" ]; then
		say "CHANGED $d"
	else
		say "NEW $d"
	fi
	[ "$MODE" = apply ] && install -D -m "$m" "$f" "$d"
done

for p in $(cat "$S/packages"); do
	apk info -e "$p" >/dev/null 2>&1 && continue
	echo "PACKAGE missing: $p"
	case "$p" in
	# the audio backends conflict: replace the PulseAudio one
	postmarketos-base-ui-audio-backend-pipewire)
		[ "$MODE" = apply ] && apk add "$p" '!postmarketos-base-ui-audio-backend-pulseaudio' ;;
	*)	[ "$MODE" = apply ] && apk add "$p" ;;
	esac
done

for a in "$S"/apks/*.apk; do
	[ -e "$a" ] || continue
	v=${a##*/}; v=${v%.apk}	# <name>-<version>-r<rel>
	apk info -e "${v%-*-*}" >/dev/null 2>&1 &&
		[ "$(apk info -e -v "${v%-*-*}" 2>/dev/null)" = "$v" ] && continue
	echo "LOCAL PACKAGE $v"
	[ "$MODE" = apply ] && apk add --allow-untrusted "$a"
done

[ "$(readlink /etc/systemd/system/plymouth-start.service)" = /dev/null ] || {
	echo "MASK plymouth-start.service (its plymouthd crash kept tty1 and froze greetd)"
	[ "$MODE" = apply ] && systemctl mask plymouth-start.service
}
# Plasma Mobile's own session service is the display manager (the link is in
# rootfs); greetd (phrog/Phosh) stays installed but disabled.
systemctl is-enabled -q greetd.service 2>/dev/null && {
	echo "DISABLE greetd.service (plasma-mobile.service is the display manager)"
	[ "$MODE" = apply ] && systemctl disable greetd.service
}
[ "$MODE" = apply ] && { systemctl daemon-reload; udevadm control --reload; glib-compile-schemas /usr/share/glib-2.0/schemas; }
# new application icons (FM radio) are found only through the hicolor cache
[ "$MODE" = apply ] && command -v gtk-update-icon-cache >/dev/null &&
	gtk-update-icon-cache -q -t -f /usr/share/icons/hicolor
# packages the scripts here need, kept in the world file so that removing an
# application that happened to pull them in does not remove them
# (begonia-charger: py3-cairo, py3-gobject3 with Pango)
for p in py3-cairo py3-gobject3 pango; do
	grep -qx "$p" /etc/apk/world && continue
	echo "WORLD $p"
	[ "$MODE" = apply ] && apk add -q "$p"
done
for u in $(cat "$S/units"); do
	systemctl is-enabled -q "$u" 2>/dev/null && continue
	echo "ENABLE $u"
	[ "$MODE" = apply ] && systemctl enable "$u"
done
for u in $(cat "$S/user-units"); do
	[ -e "/etc/systemd/user/default.target.wants/$u" ] && continue
	echo "ENABLE (user, global) $u"
	[ "$MODE" = apply ] && systemctl --global enable "$u"
done
[ "$MODE" = apply ] && echo "applied; reboot to restart the services with the new files"
exit 0
