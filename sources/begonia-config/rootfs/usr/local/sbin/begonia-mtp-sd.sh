#!/bin/sh
# begonia-mtp-sd: removable media (SD card) mounted by udisks under
# /run/media/<user>/ as extra MTP storages while umtprd runs (MTP mode of
# usb-signaller). uMTP-Responder takes run-time commands through its message
# queue: umtprd -cmd:addstorage / -cmd:rmstorage. The package config shows
# only /home. Polls /proc/mounts every 3 s (the phone is awake in MTP mode:
# a cable is plugged in). Was begonia-mtp-sd before usb-signaller (16.12.2026).

user=$(cat /etc/default_user 2>/dev/null); user=${user:-user}
OPTS="rw,removable,uid=$(id -u "$user" 2>/dev/null || echo 10000),gid=$(id -g "$user" 2>/dev/null || echo 10000)"
shown=""

name_of() { echo "SD-карта $(basename "$1")"; }

sleep 2	# let umtprd open its message queue
while :; do
	now=$(awk '$2 ~ "^/run/media/" { print $2 }' /proc/mounts | sed 's/\\040/ /g')
	echo "$now" | while IFS= read -r m; do
		[ -n "$m" ] || continue
		echo "$shown" | grep -qxF "$m" && continue
		umtprd "-cmd:addstorage:$m \"$(name_of "$m")\" $OPTS" >/dev/null 2>&1 &&
			echo "added $m as \"$(name_of "$m")\""
	done
	echo "$shown" | while IFS= read -r m; do
		[ -n "$m" ] || continue
		echo "$now" | grep -qxF "$m" && continue
		umtprd "-cmd:rmstorage:\"$(name_of "$m")\"" >/dev/null 2>&1 && echo "removed $m"
	done
	shown=$now
	sleep 3
done
