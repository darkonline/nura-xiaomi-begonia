#!/bin/sh
# Put the begonia (Xiaomi Redmi Note 8 Pro) system setup on the phone: services,
# helper programs, firmware, configs, UCM.  Kernel modules come with the kernel
# package (r31+).  Usage: deploy.sh [--check] [user@host]
#   --check  only list what differs on the phone, change nothing
set -e
MODE=apply
[ "$1" = --check ] && { MODE=check; shift; }
# --stage DIR: only build the tree for the release package (begonia-support):
# no NVRAM copies, no local apks, no phone; DIR gets rootfs/, packages, units,
# user-units, apply.sh
STAGE=
[ "$1" = --stage ] && { STAGE=$2; shift 2; }
H=${1:-phone}	# ssh alias: ~/src/tools/phone-connect.sh finds the phone (USB, Wi-Fi)
S=$HOME/src
HERE=$(cd "$(dirname "$0")" && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
R=$T/rootfs
mkdir -p "$R"

put() {	# put <mode> <source> <destination dir> [name]
	install -D -m "$1" "$2" "$R$3/${4:-$(basename "$2")}"
}
bin() {	# static aarch64 helper: (re)build when missing or older than a source
	_b=$1; shift
	_new=1
	for _s in "$_b.c" "$@"; do [ "$_b" -nt "$_s" ] || _new=0; done
	[ $_new = 1 ] || aarch64-linux-gnu-gcc -static -O2 -Wall -pthread -o "$_b" "$_b.c" "$@" -lm
	echo "$_b"
}

cp -a "$HERE/rootfs/." "$R/"

# Wi-Fi / Bluetooth (MediaTek CONNSYS)
W=$S/begonia-wifi
put 755 "$W/dist/begonia-wifi.sh" /usr/lib/begonia-wifi
put 755 "$(bin "$W/tools/wmt_tool")" /usr/lib/begonia-wifi
put 755 "$(bin "$W/tools/bt_bridge" "$W/tools/sco_bridge.c" "$W/tools/cvsd.c")" /usr/lib/begonia-wifi
for u in begonia-wmt begonia-wifi begonia-bt; do put 644 "$W/dist/$u.service" /etc/systemd/system; done
put 755 "$W/dist/50-begonia-wifi-powersave" /etc/NetworkManager/dispatcher.d
put 755 "$W/dist/52-begonia-wifi-prefer" /etc/NetworkManager/dispatcher.d	# prefer the higher-priority saved SSID (5 GHz)
# GNSS: stock mnld in a chroot (/var/lib/begonia-gps/root, made by
# begonia-gps/make-root.sh from the backup, not deployed here) + NMEA socket
G=$S/begonia-gps
put 755 "$G/dist/begonia-mnld.sh" /usr/lib/begonia-gps
put 755 "$G/logdw.py" /usr/lib/begonia-gps
put 755 "$G/begonia-gnssd.py" /usr/lib/begonia-gps
for u in begonia-mnld.service begonia-gnss.service; do put 644 "$G/dist/$u" /etc/systemd/system; done
put 644 "$G/dist/90-begonia-gnss.conf" /etc/geoclue/conf.d
# Video decoder: stock vpud in a chroot (/var/lib/begonia-vpud/root, made by
# begonia-vcodec/make-vpud-root.sh from the backup, not deployed here)
V=$S/begonia-vcodec
put 755 "$V/dist/begonia-vpud.sh" /usr/lib/begonia-vpud
put 644 "$V/dist/begonia-vpud.service" /etc/systemd/system
# Fingerprint (FPC1511): fpcd runs the stock FPC TA (imported from vendor by
# begonia-import) and serves the libfprint driver begonia_fpc over a socket
P=$S/begonia-fp
[ "$P/fpcd" -nt "$P/fpcd.c" ] && [ "$P/fpcd" -nt "$P/fpc_run.c" ] ||
	arm-linux-gnueabihf-gcc -O2 -marm -static -Wall -Wno-unused-result -Wno-unused-function \
		-Wno-unused-variable -Wl,-Ttext-segment=0x40000000 -o "$P/fpcd" "$P/fpcd.c"
put 755 "$P/fpcd" /usr/lib/begonia-fp
put 755 "$P/dist/begonia-fpcd.sh" /usr/lib/begonia-fp
put 644 "$P/dist/begonia-fpcd.service" /etc/systemd/system
put 644 "$P/dist/begonia-fp.conf" /etc/modprobe.d
put 644 "$P/dist/fprintd-begonia-fpc.conf" /etc/systemd/system/fprintd.service.d begonia-fpc.conf
# Plasma's kde-fingerprint PAM file includes Fedora's fingerprint-auth/postlogin
for f in fingerprint-auth postlogin; do put 644 "$P/dist/pam.d/$f" /etc/pam.d; done
# Wi-Fi region from the cellular network country (AM/RU), needs the gen4m of 17.12.2026
put 755 "$W/dist/begonia-regdom.sh" /usr/lib/begonia-wifi
for u in begonia-regdom.service begonia-regdom.timer; do put 644 "$W/dist/$u" /etc/systemd/system; done
# NFC (NXP NCI controller, kernel nxp-nci): poll for a tag/card, print type (root: netlink admin)
put 755 "$HERE/tools/nfc-poll" /usr/bin
# NFC app: scan button, card type and UID (nfc-poll through sudoers 92-begonia-nfc)
put 755 "$HERE/nfcapp/begonia-nfc" /usr/bin
put 644 "$HERE/nfcapp/org.begonia.Nfc.desktop" /usr/share/applications
put 644 "$HERE/nfcapp/org.begonia.Nfc.svg" /usr/share/icons/hicolor/scalable/apps
# IR remote: ir-keytable TOML remotes sent with ir-ctl (v4l-utils)
put 755 "$HERE/irapp/begonia-ir-remote" /usr/bin
put 644 "$HERE/irapp/org.begonia.IrRemote.desktop" /usr/share/applications
put 644 "$HERE/irapp/org.begonia.IrRemote.svg" /usr/share/icons/hicolor/scalable/apps
put 644 "$HERE/irapp/70-begonia-ir.rules" /etc/udev/rules.d
for f in "$HERE"/irapp/remotes/*.toml; do put 644 "$f" /usr/share/begonia-ir-remote/remotes; done
# MTP (files over USB): since Nura v26.12 the standard usb-signaller + umtprd
# (postmarketos-usb-moded) do it; our begonia-mtp services are gone.
# FM radio (MT6631): tuner tool, fm-radio command, /dev/fm for the audio group,
# firmware and settings from the stock vendor partition
put 755 "$(bin "$W/tools/fm_tool")" /usr/lib/begonia-wifi
put 755 "$W/dist/fm-radio" /usr/bin
put 644 "$W/dist/70-begonia-fm.rules" /etc/udev/rules.d
# the FM radio application (Kirigami, since 29.12.2026) is the package
# begonia-fm-radio (pmaports device/testing, source fmapp/ of begonia-wifi)
for f in fm_cust.cfg mt6631_fm_v1_patch.bin mt6631_fm_v1_coeff.bin; do
	put 644 "$S/begonia-fm/stock/$f" /lib/firmware
done
for f in WMT_SOC.cfg soc1_0_patch_mcu_2a_1_hdr.bin soc1_0_ram_mcu_2a_1_hdr.bin \
	 soc1_0_ram_wifi_2a_1_hdr.bin soc1_0_ram_bt_2a_1_hdr.bin WIFI_RAM_CODE_soc1_0_2a_1.bin \
	 wifi.cfg; do
	put 644 "$S/wifi-fw/$f" /lib/firmware
done
# this phone's own calibration (private; begonia-import reads it on a new install)
if [ -z "$STAGE" ]; then
	put 600 "$S/wifi-fw/nvram-WIFI" /var/lib/begonia-wifi
	put 600 "$S/wifi-fw/nvram-BT_Addr" /var/lib/begonia-wifi
fi

# VPU (mt6785_vpu in the kernel package's extra/): /dev/vpu for the video group
put 644 "$S/begonia-vpu/driver/dist/90-begonia-vpu.rules" /etc/udev/rules.d
# Neural networks on the VPU: begonia-npu runs programs of the NeuroPilot
# chroot (/var/lib/begonia-npu/root: stock libraries from the backup, made by
# begonia-vpu/npu/install.sh, not deployed here; not in the release yet)
[ -n "$STAGE" ] || put 755 "$S/begonia-vpu/npu/dist/begonia-npu" /usr/bin
# tflite_serve over a socket for programs (Neural Camera): socket-activated
[ -n "$STAGE" ] || for u in begonia-npud.socket begonia-npud.service; do put 644 "$S/begonia-vpu/npu/dist/$u" /etc/systemd/system; done

# Portrait mode of COSMIC Camera: the depth sensor (GC5035) streamed on the
# second CAMSV block (module option camsv1=1, rootfs/etc/modprobe.d) beside
# libcamera, and the background blur by its distance (OpenCV). The stereo
# calibration /var/lib/begonia-camera/stereo-s5kgw1-gc5035.yml is made per
# phone with begonia-camera/stereo, not deployed here; without it the app
# shows no portrait button. Not in the release yet.
if [ -z "$STAGE" ]; then
	C=$S/begonia-camera/portrait
	put 755 "$(bin "$C/depthcam")" /usr/lib/begonia-camera
	put 755 "$C/begonia-depthcam" /usr/bin
	put 755 "$C/begonia-portrait" /usr/bin
	put 644 "$C/haarcascade_frontalface_alt2.xml" /usr/share/begonia-camera
	put 644 "$C/begonia-camsv1.conf" /etc/modprobe.d
fi

# Main camera 64 MP mode (S5KGW1 modes_64m=1): the «64 MP» chip of the camera
# app (cosmic-ext-camera r18) switches the sensor to it for the shot only, the
# viewfinder stays at 16 MP. Not in the release yet.
[ -n "$STAGE" ] || put 644 "$S/begonia-camera/modprobe/begonia-s5kgw1.conf" /etc/modprobe.d

# Modem (CCCI); its NVRAM copy (/var/lib/begonia-modem) is private and is
# not deployed from here: restore it by hand from the backup if missing
M=$S/begonia-modem/tools
put 755 "$M/dist/begonia-modem.sh" /usr/lib/begonia-modem
for b in md_fsd md_rpcd ccci_mdinit at_chat; do put 755 "$(bin "$M/$b")" /usr/lib/begonia-modem; done
for u in begonia-modem-load begonia-modem-fsd begonia-modem-rpcd begonia-modem; do
	put 644 "$M/dist/$u.service" /etc/systemd/system
done
put 644 "$M/dist/ModemManager.service.d/50-begonia-modem.conf" /etc/systemd/system/ModemManager.service.d

# Audio: UCM, speaker amplifier container, PulseAudio port switching
A=$S/begonia-audio
for f in "$A"/ucm2/MediaTek/mt6785/*; do put 644 "$f" /usr/share/alsa/ucm2/MediaTek/mt6785; done
mkdir -p "$R/usr/share/alsa/ucm2/conf.d/mt6785_mt6359"
for l in mt6785-mt6359.conf mt6785_mt6359.conf; do
	ln -s ../../MediaTek/mt6785/mt6785-mt6359.conf "$R/usr/share/alsa/ucm2/conf.d/mt6785_mt6359/$l"
done
put 644 "$A/tfa-fw/tfa98xx.cnt" /lib/firmware
# begonia-pa-switch is not needed with PipeWire (17.12.2026)

printf "%s\n" iw wl-clipboard > "$T/packages"	# iw: Wi-Fi power-save dispatcher; wl-clipboard: Waydroid clipboard sync
# Plasma Mobile (17.12.2026, decision of the user), KClock for alarms,
# PipeWire as the sound server (apply.sh swaps out the PulseAudio backend)
printf "%s\n" postmarketos-ui-plasma-mobile postmarketos-ui-plasma-mobile-systemd kclock postmarketos-base-ui-audio-backend-pipewire >> "$T/packages"
# QML apps here (Compass, Level) use Qt Sensors; Torch needs only Kirigami
printf "%s\n" qt6-qtsensors >> "$T/packages"
printf "%s\n" v4l-utils >> "$T/packages"	# ir-ctl for the IR remote
[ -n "$STAGE" ] || printf "%s\n" py3-opencv >> "$T/packages"	# begonia-portrait (portrait mode)
echo "begonia-wmt.service begonia-wifi.service begonia-bt.service begonia-modem.service pstore-keep.service begonia-autosleep.service begonia-regdom.timer begonia-gnss.service begonia-ap-pmf.path begonia-import.service begonia-grow-root.service begonia-vpud.service begonia-apn.timer begonia-fpcd.service begonia-npud.socket" > "$T/units"
printf "%s\n" begonia-waydroid-mpris.service > "$T/user-units"
cp "$HERE/apply.sh" "$T/"
if [ -n "$STAGE" ]; then
	# not for other phones: passwordless sudo (this phone's owner chose it),
	# greetd (Phosh era), byte code
	rm -f "$R/etc/sudoers.d/90-user-nopasswd" "$R/etc/greetd/begonia.toml"
	rm -rf "$R/etc/systemd/system/greetd.service.d"
	find "$R" -name __pycache__ -prune -exec rm -rf {} +
	rm -rf "$STAGE"; mkdir -p "$STAGE"; cp -a "$T/." "$STAGE/"
	echo "staged in $STAGE"; exit 0
fi
# Local packages built with pmbootstrap: since Nura v26.12 they come from the
# signed local repository /var/lib/begonia-repo (key pmos@local in
# /etc/apk/keys; ModemManager with the built-in mtk-ccci plugin,
# libcamera, COSMIC Camera, iio-sensor-proxy, the kernel), not as files here.
mkdir -p "$T/apks"
cp "$HERE/apply.sh" "$T/"

ssh "$H" 'rm -rf /var/tmp/begonia-stage && mkdir -p /var/tmp/begonia-stage'
tar -C "$T" -cf - . | ssh "$H" 'tar -xf - -C /var/tmp/begonia-stage'
ssh "$H" "sudo sh /var/tmp/begonia-stage/apply.sh /var/tmp/begonia-stage $MODE; sudo rm -rf /var/tmp/begonia-stage"
