#!/bin/sh
# Listening test: 3 x (2 s speaker, 1 s pause, 2 s earpiece), 1 kHz at -20 dBFS.
# Run on the phone: sudo sh /var/tmp/spk-vs-rcv.sh
U="sudo -u user env XDG_RUNTIME_DIR=/run/user/10000"
c() { amixer -c0 -q cset name="$1" "$2"; }
SINK=$($U pactl list short sinks | cut -f1 | head -1)
$U pactl suspend-sink "$SINK" 1
c 'ADDA_DL_CH1 DL1_CH1' 1; c 'ADDA_DL_CH2 DL1_CH2' 1; c 'DAC In Mux' 'Normal Path'
for i in 1 2 3; do
	echo "SPEAKER (bottom)"; c 'RCV Mux' Open; c 'I2S3_CH1 DL1_CH1' 1; c 'I2S3_CH2 DL1_CH2' 1
	aplay -q -D hw:0,0 /var/tmp/tone1k-m20.wav; sleep 1
	echo "EARPIECE (top)"; c 'I2S3_CH1 DL1_CH1' 0; c 'I2S3_CH2 DL1_CH2' 0; c 'RCV Mux' 'Voice Playback'
	aplay -q -D hw:0,0 /var/tmp/tone1k-m20.wav; sleep 1
done
c 'RCV Mux' Open; c 'I2S3_CH1 DL1_CH1' 1; c 'I2S3_CH2 DL1_CH2' 1
$U pactl suspend-sink "$SINK" 0
