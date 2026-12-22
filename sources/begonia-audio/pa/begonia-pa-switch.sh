#!/bin/sh
# callaudiod unloads module-switch-on-port-available on every connect, even
# when it then skips the card ("lacks speaker and/or earpiece port"), so
# nothing switches to headphones.  Keep the module loaded.
# Remove once callaudiod manages the card (speaker port present).
ensure() {
	pactl list modules short | grep -q module-switch-on-port-available ||
		pactl load-module module-switch-on-port-available >/dev/null
}
# A PulseAudio started before the user logged in (SSH, a service) finds the
# PCM held by the login screen's own PulseAudio and ends up with only the
# null sink; nothing makes it look again after login. Re-select the card
# profile while the card has no ALSA sink.
sink_watch() {
	while sleep 15; do
		pactl list sinks short 2>/dev/null | grep -q alsa_output && continue
		card=$(pactl list cards short 2>/dev/null | awk '$2 ~ /^alsa_card/ { print $2; exit }')
		[ -n "$card" ] || continue
		prof=$(pactl list cards 2>/dev/null | sed -n 's/^\tActive Profile: //p' | head -1)
		[ -n "$prof" ] && [ "$prof" != off ] || continue
		pactl set-card-profile "$card" off &&
			pactl set-card-profile "$card" "$prof" &&
			pactl list sinks short | grep -q alsa_output &&
			logger -t begonia-pa-switch "no ALSA sink: re-selected profile $prof"
	done
}
sleep 3
ensure
sink_watch &
pactl subscribe | while read -r l; do
	case "$l" in
	*"'remove' on module"*) sleep 1; ensure ;;
	esac
done
