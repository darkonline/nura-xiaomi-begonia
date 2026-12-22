#!/bin/sh
# record 2 s from the PA mic source with PGA_L input $1 (AIN0|AIN1|None), PGA1 gain $2
U="sudo -u user env XDG_RUNTIME_DIR=/run/user/10000"
$U parecord --raw --format=s16le --rate=48000 --channels=1 -d alsa_input.platform-sound.HiFi__Mic__source /var/tmp/m-$1.raw &
R=$!; sleep 0.7
amixer -c0 -q cset name='PGA_L_Mux' "$1"; amixer -c0 -q cset name='PGA1 Volume' "$2"
sleep 2.5; kill $R
amixer -c0 -q cset name='PGA_L_Mux' AIN0
