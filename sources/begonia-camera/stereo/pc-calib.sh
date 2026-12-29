#!/bin/bash
# PC side of the stereo calibration: the board full-screen on the monitor,
# exposure/focus and then the pairs on the phone (ssh host "phone"), the
# status line under the board guides the person, a shutter sound per pair
# both cameras can use.
#   pc-calib.sh BOARD.png STATUSFILE [GOOD_PAIRS [still]]
# "still": no exposure/focus step (cam.env of the last run), pairs only from
# a phone held still (calibgrab2.py), over distances from 25 cm to 1.2 m.
B=$1 S=$2 N=${3:-45} MODE=${4:-}
D=$(dirname "$(readlink -f "$0")")
SND=/usr/share/sounds/freedesktop/stereo/camera-shutter.oga
st() { printf '%s\n%s' "$1" "$2" > "$S.tmp" && mv "$S.tmp" "$S"; }
hint() {
	local g=$1
	if [ $g -lt 8 ]; then echo "Прямо, ~50 см: медленно водите, чтобы доска побывала во всех углах кадра"
	elif [ $g -lt 16 ]; then echo "Медленно наклоняйте телефон влево и вправо (до 30°)"
	elif [ $g -lt 24 ]; then echo "Медленно наклоняйте телефон вверх и вниз (до 30°)"
	elif [ $g -lt 32 ]; then echo "Ближе, ~30 см, и поверните телефон наискосок"
	elif [ $g -lt 40 ]; then echo "Дальше, ~80–100 см, доска в разных частях кадра"
	else echo "Ещё немного — любые положения"; fi
}
hint2() {
	local g=$1
	if [ $g -lt 6 ]; then echo "~60 см, прямо. Замрите на 1–2 с до щелчка, потом новое положение"
	elif [ $g -lt 12 ]; then echo "Близко, 25–30 см (доска может не влезать в кадр — это нормально)"
	elif [ $g -lt 18 ]; then echo "Далеко, 1–1,2 м"
	elif [ $g -lt 26 ]; then echo "~50 см, наклоны влево, вправо, вверх, вниз (до 30°)"
	elif [ $g -lt 34 ]; then echo "Доска в углах кадра, телефон наискосок"
	else echo "Любые положения, разные расстояния"; fi
}
st "Калибровка камер" "Сейчас начнём"
python3 "$D/boardview.py" "$B" "$S" &
V=$!
trap 'kill $V 2>/dev/null' EXIT
if [ "$MODE" = still ]; then
	for i in $(seq 15 -1 1); do
		st "Через $i с — съёмка: в каждом положении замрите на 1–2 с до щелчка" \
		   "Лучше держать двумя руками, локти на столе"
		sleep 1
	done
	ssh phone "cd /var/tmp/stereo && rm -rf calib2 && python3 calibgrab2.py /var/tmp/stereo/calib2 $N 400" |
	while read -r n k0 k1 c mot state g; do
		echo "$n $k0 $k1 $c $mot $state $g"
		case $state in
		keep) msg="Щёлк! Новое положение"; { pw-play "$SND" >/dev/null 2>&1 & } ;;
		still) msg="Держите неподвижно" ;;
		same) msg="Смените положение" ;;
		*) msg="Доска не видна: основная $k0, глубина $k1 углов" ;;
		esac
		st "Пар: $g из $N  ·  $msg" "$(hint2 $g)"
	done
	st "Готово! Можно положить телефон" ""
	sleep 4
	exit 0
fi
for i in $(seq 20 -1 1); do
	st "Через $i с: телефон задней стороной на доску, ~60 см, держать неподвижно" \
	   "(сначала подбор экспозиции и фокуса, ~30 с)"
	sleep 1
done
st "Не двигайте телефон: подбираю экспозицию и фокус (~30 с)" ""
ssh phone 'cd /var/tmp/stereo && python3 ae.py' | while read -r l; do
	echo "$l"
	case "$l" in ae*|focus*) st "Не двигайте телефон: подбираю экспозицию и фокус (~30 с)" "${l:0:90}" ;; esac
done
st "Начинаю съёмку пар" "$(hint 0)"
ssh phone "cd /var/tmp/stereo && rm -rf calib && python3 calibgrab.py /var/tmp/stereo/calib $N 160" |
while read -r n k0 k1 c g; do
	echo "$n $k0 $k1 $c $g"
	st "Годных пар: $g из $N  ·  углов: основная $k0, глубина $k1" "$(hint $g)"
	[ "$c" -ge 12 ] && { pw-play "$SND" >/dev/null 2>&1 & }
done
st "Готово! Можно положить телефон" ""
sleep 4
