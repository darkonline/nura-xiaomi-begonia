#!/bin/sh
# begonia-autosleep: suspend the phone while the screen is off and nothing needs it awake.
#
# Phosh blanks the screen but never suspends by itself (gsd-power suspends only
# after a long idle time and not again after a wakeup). This loop suspends
# through logind when the screen has been off for DELAY_OFF seconds, and again
# DELAY_WAKE seconds after each wakeup (Wi-Fi, modem, timer), unless:
#   - a USB host (computer) is connected: the gadget is in use and the
#     suspend would fail; a wall charger alone (UDC "not attached"/"powered")
#     does not keep the phone awake, but then the RTC wakes it every
#     CHARGE_WAKE seconds so the battery manager keeps watching the charge
#     (sw JEITA temperature limits, end of charge), as the stock kernel's
#     charger thread does with its alarm,
#   - sound is playing (any ALSA stream RUNNING: music, FM radio, a call;
#     or a Bluetooth A2DP transport active),
#   - the Wi-Fi hotspot is on (wlan0 in AP mode),
#   - a camera streams (mtk-camsv runtime-active),
#   - a voice call exists in ModemManager (the screen is off by proximity),
#   - someone is logged in over SSH (unless IGNORE_SSH=1),
#   - a program holds a logind "block" inhibitor for sleep,
#   - /run/begonia-autosleep.off exists (temporary switch-off).
#   - a GNOME Clocks alarm is due within ALARM_AWAKE seconds or ringing.
# Before each suspend the RTC alarm is set ALARM_EARLY seconds before the next
# GNOME Clocks alarm; ALARM_LAUNCH seconds before it, Clocks is started for
# ALARM_USER if it is not running (it rings only while running).
# Wakeups: power key, RTC alarms, Wi-Fi (WoW), Bluetooth, modem (calls, SMS).
# How: SLEEP_VIA=direct (default) writes "mem" to /sys/power/state, as
# Android's autosleep does. The logind path (SLEEP_VIA=logind, systemctl
# suspend) sends PrepareForSleep, and on every resume gsd-power turns the
# screen on (its resume action, meant for laptops) and NetworkManager drops
# and reconnects Wi-Fi (it takes Wake-on-WLAN devices down "belatedly") —
# for each wakeup by a charger, the gauge or a Wi-Fi packet. Without it the
# screen stays off until the power key (Phosh) or an alarm turns it on.
# Kernel side: mt6785-spm-suspend (r38+); without it (recovery, old kernels) the
# loop exits at start.

DELAY_OFF=20
DELAY_WAKE=10
IGNORE_SSH=0
ALARM_USER=user
ALARM_EARLY=45
ALARM_AWAKE=90
ALARM_LAUNCH=25
ALARM_VOLUME=70
CHARGE_WAKE=60
SLEEP_VIA=direct
[ -r /etc/begonia-autosleep.conf ] && . /etc/begonia-autosleep.conf

log() { echo "$*"; }

journalctl -k -b --no-pager -q | grep -q "mt6785-spm: system suspend through the SPM (.*running)" || {
	log "SPM suspend driver not active in this boot, autosleep off"
	exit 0
}

screen_off() {
	for f in /sys/class/drm/card*-DSI-*/dpms; do
		[ -r "$f" ] || return 1
		[ "$(cat "$f")" = Off ] || return 1
	done
	return 0
}

# a charger or a USB cable is connected
charging() {
	for f in /sys/class/power_supply/mt6360-chg*/online; do
		[ "$(cat "$f" 2>/dev/null)" = 1 ] && return 0
	done
	return 1
}

# no USB host on the cable: the gadget never got a bus reset from one
usb_host_free() {
	for f in /sys/class/udc/*/state; do
		[ -r "$f" ] || continue
		case "$(cat "$f")" in
		"not attached"|powered) ;;
		*) return 1 ;;
		esac
	done
	return 0
}

# prints the first reason to stay awake, nothing if none
blocker() {
	[ -e /run/begonia-autosleep.off ] && { echo "switched off"; return; }
	screen_off || { echo screen; return; }
	charging && ! usb_host_free && { echo "cable"; return; }
	# OTG: a device on our USB host (stick, keyboard, headset): the SSUSB
	# IP does not sleep with it attached (suspend fails with EBUSY)
	ls /sys/bus/usb/devices/ 2>/dev/null | grep -qE '^[0-9]+-[0-9.]+$' && { echo "usb device"; return; }
	grep -qs "state: RUNNING" /proc/asound/card*/pcm*/sub*/status && { echo "sound"; return; }
	# Bluetooth audio (A2DP) bypasses ALSA: a BlueZ media transport is
	# "active" while it streams
	for t in $(busctl --list tree org.bluez 2>/dev/null | grep -E '/fd[0-9]+$'); do
		busctl get-property org.bluez "$t" org.bluez.MediaTransport1 State 2>/dev/null |
			grep -q '"active"' && { echo "bluetooth audio"; return; }
	done
	# Wi-Fi hotspot (standard NM/Phosh one runs wlan0 as AP): clients
	# lose it while the phone sleeps
	iw dev 2>/dev/null | grep -q "type AP" && { echo "hotspot"; return; }
	# a camera streams (camsv is runtime-active only while a stream runs):
	# suspending in the middle of a camsv stream was never tested, and a
	# camera app keeps streaming with the screen off
	for f in /sys/bus/platform/drivers/mtk-camsv/*/power/runtime_status; do
		[ "$(cat "$f" 2>/dev/null)" = active ] && { echo "camera"; return; }
	done
	# modem exception handling / restart: the ccci FSM holds md1_wakelock
	# (and 30 s after a stop); the service is restarting meanwhile.
	# Plain writes to /sys/power/state ignore kernel wakeup sources, and the
	# wakeup_count handshake cannot be used: gen4m takes TX wakelocks in
	# its PM notifier (Wake-on-WLAN setup), so every freeze aborted
	# (24.12.2026). Suspending here made a modem exception take ~9 min.
	for w in /sys/class/wakeup/*; do
		[ "$(cat "$w/name" 2>/dev/null)" = md1_wakelock ] &&
			[ "$(cat "$w/active_time_ms" 2>/dev/null)" -gt 0 ] 2>/dev/null &&
			{ echo "modem (kernel)"; return; }
	done
	case "$(systemctl show -P SubState begonia-modem 2>/dev/null)" in
	start|start-pre|start-post|auto-restart|stop|stop-post|final-sigterm)
		echo "modem restart"; return ;;
	esac
	# satellite receiver on (GeoClue/navigation reads the NMEA socket)
	[ -e /run/begonia-gnss/active ] && { echo "gnss"; return; }
	if [ "$IGNORE_SSH" != 1 ] && [ ! -e /run/begonia-autosleep.ignore-ssh ]; then
		# local port 22 (0016), state ESTABLISHED (01)
		awk '$2 ~ /:0016$/ && $4 == "01" { f = 1 } END { exit !f }' \
			/proc/net/tcp /proc/net/tcp6 2>/dev/null && { echo "ssh"; return; }
	fi
	busctl call org.freedesktop.login1 /org/freedesktop/login1 \
		org.freedesktop.login1.Manager ListInhibitors 2>/dev/null |
		grep -o '"[^"]*" "[^"]*" "[^"]*" "[^"]*"' |
		awk -F'"' '$8 == "block" && $2 ~ /(^|:)sleep(:|$)/ { print "inhibitor " $4; exit }'
	if command -v mmcli >/dev/null && mmcli -L 2>/dev/null | grep -q Modem/; then
		mmcli -m any --voice-list-calls 2>/dev/null | grep -q "/Call/" && { echo "call"; return; }
	fi
}

# "<epoch of the next alarm> <ringing>"
alarm_info() { /usr/local/sbin/begonia-next-alarm "$ALARM_USER" 2>/dev/null || echo "0 0"; }

# pactl on the user's PulseAudio (root may connect with the user's cookie)
upa() {
	h=$(getent passwd "$ALARM_USER" | cut -d: -f6); u=$(id -u "$ALARM_USER")
	PULSE_SERVER=unix:/run/user/$u/pulse/native PULSE_COOKIE=$h/.config/pulse/cookie \
		LC_ALL=C pactl "$@" 2>/dev/null
}

# pid of a process of a user by its name (/proc/<pid>/comm); busybox
# pgrep -x does not match /usr/libexec/phosh
user_pid() {
	uid=$(id -u "$1") || return
	for d in /proc/[0-9]*; do
		[ "$(cat "$d/comm" 2>/dev/null)" = "$2" ] || continue
		[ "$(stat -c %u "$d" 2>/dev/null)" = "$uid" ] && { echo "${d#/proc/}"; return; }
	done
}

# start GNOME Clocks in the user's session when an alarm is near
alarm_launch() {
	set -- $(alarm_info)
	n=$(date +%s)
	# Phosh keeps the screen off for the alarm: light it (stays locked)
	# and, like a phone's own alarm volume, make it audible even when the
	# sound is turned down or muted; the user's volume comes back after
	if [ "$2" = 1 ]; then
		if [ "$alarm_lit" != 1 ]; then
			busctl --user -M "$ALARM_USER@.host" set-property \
				org.gnome.Mutter.DisplayConfig /org/gnome/Mutter/DisplayConfig \
				org.gnome.Mutter.DisplayConfig PowerSaveMode i 0 2>/dev/null
			alarm_vol=$(upa get-sink-volume @DEFAULT_SINK@ | sed -n 's|.* \([0-9]*\)%.*|\1|p' | head -1)
			alarm_mute=$(upa get-sink-mute @DEFAULT_SINK@ | sed -n 's/^Mute: //p')
			if [ "$alarm_mute" = yes ] || [ "${alarm_vol:-0}" -lt "$ALARM_VOLUME" ]; then
				upa set-sink-mute @DEFAULT_SINK@ 0
				upa set-sink-volume @DEFAULT_SINK@ "$ALARM_VOLUME%"
				alarm_raised=1
				log "alarm ringing: volume ${alarm_vol}% mute ${alarm_mute} -> ${ALARM_VOLUME}%"
			fi
		fi
		alarm_lit=1
	else
		if [ "$alarm_raised" = 1 ]; then
			upa set-sink-volume @DEFAULT_SINK@ "${alarm_vol}%"
			[ "$alarm_mute" = yes ] && upa set-sink-mute @DEFAULT_SINK@ 1
			alarm_raised=0
		fi
		alarm_lit=0
	fi
	if [ "$2" = 1 ] || { [ "$1" != 0 ] && [ $(( $1 - n )) -le "$ALARM_LAUNCH" ]; }; then
		[ -n "$(user_pid "$ALARM_USER" gnome-clocks)" ] && return
		# the user manager has no WAYLAND_DISPLAY: take the one Phosh uses
		p=$(user_pid "$ALARM_USER" phosh)
		w=$([ -n "$p" ] && tr '\0' '\n' < /proc/$p/environ | sed -n 's/^WAYLAND_DISPLAY=//p')
		if [ -z "$w" ]; then
			[ "$alarm_warned" = 1 ] || log "alarm due, but $ALARM_USER is not logged in: cannot ring"
			alarm_warned=1
			return
		fi
		log "alarm due: starting GNOME Clocks"
		systemd-run --user -M "$ALARM_USER@" --collect -q \
			--setenv=WAYLAND_DISPLAY="$w" --setenv=XDG_SESSION_TYPE=wayland \
			gnome-clocks
	fi
}

stats() { echo "$(cat /sys/power/suspend_stats/success) $(cat /sys/power/suspend_stats/fail)"; }

now() { cut -d. -f1 /proc/uptime; }

ready=0		# uptime when the phone became free to sleep (0: not free)
delay=$DELAY_OFF
last=$(stats)
log "autosleep running (screen off ${DELAY_OFF} s, after a wakeup ${DELAY_WAKE} s)"
tick=0
while :; do
	sleep 2
	tick=$((tick + 1))
	[ $((tick % 5)) = 0 ] && alarm_launch
	s=$(stats)
	if [ "$s" != "$last" ]; then	# resumed (or failed) since the last look
		last=$s; ready=$(now); delay=$DELAY_WAKE
	fi
	b=$(blocker)
	if [ -n "$b" ]; then
		[ "$b" != "$lastb" ] && [ "$b" != screen ] && log "staying awake: $b"
		lastb=$b
		ready=0
		[ "$b" = screen ] && delay=$DELAY_OFF
		continue
	fi
	lastb=
	[ "$ready" = 0 ] && { ready=$(now); continue; }
	[ $(( $(now) - ready )) -lt "$delay" ] && continue

	# alarms: stay awake close to one, else let the RTC wake us before it
	set -- $(alarm_info)
	if [ "$2" = 1 ] || { [ "$1" != 0 ] && [ $(( $1 - $(date +%s) )) -le "$ALARM_AWAKE" ]; }; then
		log "staying awake: alarm"
		ready=0
		continue
	fi
	echo 0 > /sys/class/rtc/rtc0/wakealarm
	wake=0
	[ "$1" != 0 ] && wake=$(( $1 - ALARM_EARLY ))
	if charging; then	# wall charger: wake up regularly for the charge checks
		c=$(( $(date +%s) + CHARGE_WAKE ))
		{ [ "$wake" = 0 ] || [ "$c" -lt "$wake" ]; } && wake=$c
	fi
	[ "$wake" != 0 ] && echo "$wake" > /sys/class/rtc/rtc0/wakealarm

	if [ "$SLEEP_VIA" = logind ]; then
		systemctl suspend || { sleep 30; continue; }
		# wait until the kernel finished (counters move) or give up after 60 s
		t=0
		while [ "$(stats)" = "$last" ] && [ $t -lt 60 ]; do sleep 1; t=$((t + 1)); done
	else
		sync
		# returns after the resume, or at once with an error (EBUSY...)
		echo mem 2>/dev/null > /sys/power/state
	fi
	s=$(stats)
	if [ "${s#* }" != "${last#* }" ]; then
		step=$(cat /sys/power/suspend_stats/last_failed_step 2>/dev/null)
		log "suspend failed: $step $(cat /sys/power/suspend_stats/last_failed_dev 2>/dev/null) errno $(cat /sys/power/suspend_stats/last_failed_errno 2>/dev/null)"
		# an abort while freezing (wakeup IRQ) is no device fault
		[ "$step" = freeze ] || sleep 30
	fi
	last=$s; ready=$(now); delay=$DELAY_WAKE
done
