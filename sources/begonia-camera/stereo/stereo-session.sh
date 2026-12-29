#!/bin/sh
# begonia: second CAMSV block for the stereo pair (main S5KGW1 on CAMSV0,
# depth GC5035 on CAMSV1).  Run as the desktop user (sudo without password).
# ONLY WITH A PERSON NEXT TO THE PHONE (CAMSV1 DMA, see Ж12).
#   stereo-session.sh up     stop PipeWire, camsv1=1, links, /var/tmp/stereo/devs.env
#   stereo-session.sh down   camsv back to one node, PipeWire back
set -eu
export XDG_RUNTIME_DIR=/run/user/$(id -u)
OUT=/var/tmp/stereo
mkdir -p $OUT
case "${1:-}" in
up)
	systemctl --user stop pipewire-pulse.socket pipewire-pulse wireplumber pipewire pipewire.socket
	sudo touch /run/begonia-autosleep.off
	sleep 1
	sudo modprobe -r mtk_camsv_mt6785
	sudo modprobe mtk_camsv_mt6785 camsv1=1
	sleep 2
	M=$(for m in /dev/media*; do media-ctl -d $m -p 2>/dev/null | grep -q mtk-camsv1 && echo $m; done | head -1)
	[ -n "$M" ] || { echo "no mtk-camsv1 node"; exit 1; }
	media-ctl -d $M -r
	media-ctl -d $M -l '"s5kgw1 2-002d":0->"mtk-camsv0":0[1]'
	media-ctl -d $M -l '"gc5035 6-0037":0->"mtk-camsv1":0[1]'
	{
		echo "M=$M"
		echo "V0=$(media-ctl -d $M -e mtk-camsv0)"
		echo "V1=$(media-ctl -d $M -e mtk-camsv1)"
		echo "S0=$(media-ctl -d $M -e 's5kgw1 2-002d')"
		echo "S1=$(media-ctl -d $M -e 'gc5035 6-0037')"
		echo "L0=$(media-ctl -d $M -e 'dw9719 2-000c')"
	} > $OUT/devs.env
	cat $OUT/devs.env
	;;
down)
	sudo modprobe -r mtk_camsv_mt6785
	sudo modprobe mtk_camsv_mt6785
	systemctl --user start pipewire.socket pipewire wireplumber pipewire-pulse.socket
	sudo rm -f /run/begonia-autosleep.off
	;;
*)
	echo "usage: $0 up|down"; exit 2 ;;
esac
