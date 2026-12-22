#!/bin/sh
# tone on speaker (spk) or earpiece (rcv); record bottom mic AIN0 (L) and top mic AIN2 (R), PGA gains 0
U="sudo -u user env XDG_RUNTIME_DIR=/run/user/10000"
c() { amixer -c0 -q cset name="$1" "$2"; }
SINK=$($U pactl list short sinks | cut -f1 | head -1)
$U parecord --raw --format=s16le --rate=48000 --channels=2 -d alsa_input.platform-sound.HiFi__Mic__source /var/tmp/two-$1.raw &
R=$!
$U pactl suspend-sink $SINK 1
sleep 1
c 'PGA1 Volume' 0; c 'PGA2 Volume' 0
c MISO1_MUX UL1_CH2; c ADC_R_Mux 'Right Preamplifier'; c PGA_R_Mux AIN2
c 'UL1_CH2 ADDA_UL_CH2' 1; c 'UL1_CH2 ADDA_UL_CH1' 0
c 'ADDA_DL_CH1 DL1_CH1' 1; c 'ADDA_DL_CH2 DL1_CH2' 1
if [ "$1" = spk ]; then c 'RCV Mux' Open; c 'I2S3_CH1 DL1_CH1' 1; c 'I2S3_CH2 DL1_CH2' 1
else c 'I2S3_CH1 DL1_CH1' 0; c 'I2S3_CH2 DL1_CH2' 0; c 'RCV Mux' 'Voice Playback'; fi
sleep 1
aplay -q -D hw:0,0 /var/tmp/tone1k-m20.wav
sleep 0.5; kill $R
c 'RCV Mux' Open; c 'I2S3_CH1 DL1_CH1' 1; c 'I2S3_CH2 DL1_CH2' 1
c MISO1_MUX UL1_CH1; c 'UL1_CH2 ADDA_UL_CH2' 0; c 'UL1_CH2 ADDA_UL_CH1' 1; c ADC_R_Mux Idle; c PGA_R_Mux None
$U pactl suspend-sink $SINK 0
