#!/bin/sh
# speaker tone (44.1 kHz file) recorded by the bottom mic with PGA1 gain $1
U="sudo -u user env XDG_RUNTIME_DIR=/run/user/10000"
$U parecord --raw --format=s16le --rate=48000 --channels=2 -d alsa_input.platform-sound.HiFi__Mic__source /var/tmp/lg$1.raw &
R=$!; sleep 0.8; amixer -c0 -q cset name='PGA1 Volume' $1; sleep 0.5
$U paplay /var/tmp/tone441.wav; sleep 0.7; kill $R
