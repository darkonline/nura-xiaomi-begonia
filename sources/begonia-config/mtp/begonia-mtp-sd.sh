#!/bin/sh
# begonia-mtp-sd: show removable media (SD card) mounted by udisks under
# /run/media/<user>/ as extra MTP storages, while begonia-mtp runs.
# uMTP-Responder takes runtime commands: -cmd:addstorage / -cmd:rmstorage.
# Polls /proc/mounts every 3 s (processes are frozen while the phone sleeps).

UMTPRD=/usr/lib/begonia-mtp/umtprd
OPTS="rw,removable,uid=10000,gid=10000"
shown=""	# "<mountpoint>|<name>" lines

name_of() {	# SD-карта, or SD-карта (LABEL) when several are mounted
	echo "SD-карта $(basename "$1")"
}

while :; do
	now=$(awk '$2 ~ "^/run/media/" { print $2 }' /proc/mounts | sed 's/\\040/ /g')
	# new mounts
	echo "$now" | while IFS= read -r m; do
		[ -n "$m" ] || continue
		echo "$shown" | grep -qxF "$m" && continue
		$UMTPRD "-cmd:addstorage:$m \"$(name_of "$m")\" $OPTS" &&
			echo "added $m as \"$(name_of "$m")\""
	done
	# gone
	echo "$shown" | while IFS= read -r m; do
		[ -n "$m" ] || continue
		echo "$now" | grep -qxF "$m" && continue
		$UMTPRD "-cmd:rmstorage:\"$(name_of "$m")\"" && echo "removed $m"
	done
	shown=$now
	sleep 3
done
