#!/bin/sh
# Light sensor calibration against a reference lux meter (iPhone).
# Lay both phones side by side, screens up, same light. For each step enter
# the reference lux; the script samples the TSL2591 at gain 25 and 428.
D=$(dirname $(grep -l tsl2591 /sys/bus/iio/devices/*/name))
OUT=/var/tmp/lux-cal.csv
G0=$(cat $D/calibscale)
echo "ref_lux,gain,lux_input,both_raw,ir_raw" > $OUT
sample() {
	echo $1 > $D/calibscale; sleep 1
	for i in 1 2 3; do
		l=$(cat $D/in_illuminance_input); b=$(cat $D/in_intensity_both_raw); r=$(cat $D/in_intensity_ir_raw)
		echo "$2,$1,$l,$b,$r" >> $OUT; printf "   gain %-4s lux=%-10s both=%-6s ir=%s\n" $1 $l $b $r
		sleep 0.4
	done
}
for step in "darkness (cover both sensors / lights off)" "room light" "near a lamp" "daylight / window (or phone flashlight from 30 cm)"; do
	echo; echo ">>> $step"
	printf "    iPhone lux (empty = skip, q = finish): "; read ref
	[ "$ref" = q ] && break
	[ -z "$ref" ] && continue
	sample 25 $ref; sample 428 $ref
done
echo $G0 > $D/calibscale
echo; echo "Saved: $OUT"
