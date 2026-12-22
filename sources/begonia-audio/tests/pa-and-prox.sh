#!/bin/sh
# 1) 3 s tone through PulseAudio default sink (what apps use)
# 2) 20 s of proximity readings: cover the top of the screen with a palm 2-3 times
U="sudo -u user env XDG_RUNTIME_DIR=/run/user/10000"
P=$(dirname $(grep -l stk3310 /sys/bus/iio/devices/*/name))
echo "Default sink: $($U pactl get-default-sink)"
echo ">>> Tone through PulseAudio (3 s) - where is it heard?"
$U paplay /var/tmp/tone441.wav
echo ">>> Proximity, 20 s: cover the top part of the screen with your palm 2-3 times"
echo "    (near level = $(cat $P/in_proximity_nearlevel))"
i=0; while [ $i -lt 40 ]; do
	printf "%3d  prox=%s\n" "$i" "$(cat $P/in_proximity_raw)"
	sleep 0.5; i=$((i+1))
done | tee /var/tmp/prox.log
