#!/bin/bash
# PC side of a test portrait: the main camera preview on the monitor while the
# person aims (AIM_S seconds), then the pair taken as soon as the phone is
# still (viewfinder.py), depth and background blur (depth.py).
#   pc-portrait.sh BG.png STATUSFILE NAME [AIM_S]
B=$1 S=$2 NAME=$3 W=${4:-20}
D=$(dirname "$(readlink -f "$0")")
SND=/usr/share/sounds/freedesktop/stereo/camera-shutter.oga
PV=$S.preview.png
st() { printf '%s\n%s' "$1" "$2" > "$S.tmp" && mv "$S.tmp" "$S"; }
st "Запуск видоискателя…" ""
rm -f "$PV"
python3 "$D/boardview.py" "$B" "$S" "$PV" &
V=$!
trap 'kill $V 2>/dev/null' EXIT
ssh phone "cd /var/tmp/stereo && timeout 200 python3 viewfinder.py /var/tmp/stereo/$NAME $W" |
while read -r a b c; do
	case $a in
	vf)
		printf '%s' "$c" | python3 -c "
import base64, io, sys
from PIL import Image
Image.open(io.BytesIO(base64.b64decode(sys.stdin.read()))).save('$PV.tmp.png')" && mv "$PV.tmp.png" "$PV"
		if [ "$b" -gt 0 ]; then st "Наведите: предмет в 50–70 см, позади — комната" "Снимок через $b с"
		else st "Замрите — снимаю" ""; fi ;;
	keep) echo "keep $b $c"; { pw-play "$SND" >/dev/null 2>&1 & }
		st "Снято! Можно опустить телефон" "считаю глубину…" ;;
	still) st "Замрите — снимаю" "(телефон двигается: $c px)" ;;
	esac
done
ssh phone "cd /var/tmp/stereo && python3 depth.py $NAME 0 stereo2.yml /var/tmp/stereo/$NAME/out" | tail -3
st "Готово" ""
sleep 2
