#!/bin/sh
# vpu-photo-demo.sh [MINUTES]: a neural network on the VPU to see with your
# own eyes. For MINUTES (default 30) every new photo of the Camera app is
# classified by MobileNet v1 (uint8, 1000 ImageNet classes) on the VPU through
# the stock TFLite (begonia-npu tflite_run -m neuron); the top 3 pop up as a
# notification together with the VPU time and the VPU core run counter. As root.
# Model (not in this repository): mobilenet_v1_1.0_224_quant_and_labels.zip of
# the TensorFlow model storage (Apache 2.0), unpacked into
# /var/lib/begonia-npu/models (VPU_DEMO_MODELS).
# VPU_DEMO_DIR: folder to watch (default: Pictures/Camera of the user of seat0),
# VPU_DEMO_QUIET=1: log only (/run/vpu-demo.log), no notifications.
set -u
MIN=${1:-30}
M=${VPU_DEMO_MODELS:-/var/lib/begonia-npu/models}
MODEL=$M/mobilenet_v1_1.0_224_quant.tflite
LABELS=$M/labels_mobilenet_quant_v1_224.txt
LOG=/run/vpu-demo.log
ST=/sys/bus/platform/devices/19100000.vpu/status
[ "$(id -u)" = 0 ] || { echo "vpu-photo-demo: run as root" >&2; exit 1; }
[ -f "$MODEL" ] && [ -f "$LABELS" ] || { echo "vpu-photo-demo: no model in $M" >&2; exit 1; }
U=${VPU_DEMO_USER:-$(loginctl list-sessions --no-legend 2>/dev/null | awk '$4 == "seat0" { print $3; exit }')}
U=${U:-user}
UID_=$(id -u "$U")
DIR=${VPU_DEMO_DIR:-$(sudo -u "$U" xdg-user-dir PICTURES)/Camera}
W=$(mktemp -d /run/vpu-demo.XXXXXX)
trap 'rm -rf "$W"' EXIT
trap 'exit 0' TERM INT
cp "$MODEL" "$W/m.tflite"
touch "$W/start" "$W/done"
cd "$W" || exit 1

notify() {
	[ -n "${VPU_DEMO_QUIET:-}" ] && return
	sudo -u "$U" env DBUS_SESSION_BUS_ADDRESS="unix:path=/run/user/$UID_/bus" \
		notify-send -a "Нейросеть на VPU" -i camera-photo "$1" "$2"
}
runs() { grep -o 'runs [0-9]*' "$ST" | awk '{ s += $2 } END { print s + 0 }'; }
up() { cut -d' ' -f1 /proc/uptime; }

echo "$(date +%T) watching $DIR for $MIN min" >> "$LOG"
notify "Нейросеть на VPU ждёт снимков" "$MIN мин: сфотографируйте предмет (в центре кадра) — ответ появится здесь через пару секунд. Названия — английские (классы ImageNet)."
n=0
end=$(( $(date +%s) + MIN * 60 ))
while [ "$(date +%s)" -lt "$end" ]; do
	find "$DIR" -maxdepth 1 -type f \( -iname '*.jpg' -o -iname '*.jpeg' \) -newer "$W/start" 2>/dev/null | sort > "$W/new"
	while read -r f; do
		grep -qxF "$f" "$W/done" && continue
		echo "$f" >> "$W/done"
		t0=$(up)
		# wait until the camera has finished writing the file
		s0=-1
		s1=$(stat -c %s "$f")
		while [ "$s0" != "$s1" ]; do
			sleep 0.3
			s0=$s1
			s1=$(stat -c %s "$f")
		done
		rm -f in.rgb out.0
		ffmpeg -nostdin -v error -i "$f" -frames:v 1 \
			-vf 'scale=224:224:force_original_aspect_ratio=increase,crop=224:224' \
			-pix_fmt rgb24 -f rawvideo -y in.rgb 2>> "$LOG"
		if [ "$(stat -c %s in.rgb 2>/dev/null)" != 150528 ]; then
			echo "$(date +%T) ${f##*/}: cannot decode" >> "$LOG"
			continue
		fi
		r0=$(runs)
		begonia-npu tflite_run -m neuron -n 3 -o out m.tflite in.rgb > run.log 2>&1
		r1=$(runs)
		if [ ! -s out.0 ]; then
			echo "$(date +%T) ${f##*/}: no result" >> "$LOG"
			cat run.log >> "$LOG"
			continue
		fi
		ms=$(sed -n 's/^neuron: .* then \([0-9.]*\) ms avg.*/\1/p' run.log)
		top=$(python3 -I -c '
import sys
p = open(sys.argv[1], "rb").read()
lab = open(sys.argv[2]).read().split("\n")
for i in sorted(range(len(p)), key=lambda i: -p[i])[:3]:
    print("%s — %d %%" % (lab[i], round(p[i] * 100 / 256)))
' out.0 "$LABELS")
		t1=$(up)
		all=$(awk -v a="$t0" -v b="$t1" 'BEGIN { printf "%.1f", b - a }')
		n=$((n + 1))
		first=$(echo "$top" | sed -n 1p)
		rest=$(echo "$top" | sed -n '2,3p')
		echo "$(date +%T) ${f##*/}: $(echo "$top" | tr '\n' ';') VPU ${ms} ms, core runs +$((r1 - r0)), total ${all} s" >> "$LOG"
		notify "VPU: $first" "$(printf '%s\n%s мс на VPU (ядра VPU: +%s запусков), всего %s с' "$rest" "$ms" "$((r1 - r0))" "$all")"
	done < "$W/new"
	sleep 1
done
echo "$(date +%T) done, $n photos" >> "$LOG"
notify "Нейросеть на VPU: показ закончен" "Распознано снимков: $n"
