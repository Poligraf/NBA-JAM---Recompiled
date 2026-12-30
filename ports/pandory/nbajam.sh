#!/bin/sh
# NBA Jam launcher for Pandory DX. Lives in <card>/roms_pandory/scripts/; the game is in <card>/pandory/nbajam/.
# An argument is passed to the game, e.g.  nbajam.sh --game nbajamte  (nbajam, nbajamte, nbajamse, nbahangt, nbamht).
BIN_NAME="NBAJamRecomp"
GAME_DIR=""
for DIR in \
    "/media/usb0/pandory/nbajam" \
    "/media/sdcard/pandory/nbajam" \
    "/mnt/sdcard/pandory/nbajam" \
    "/media/mmcblk1p1/pandory/nbajam"
do
    if [ -x "${DIR}/${BIN_NAME}" ]; then GAME_DIR="$DIR"; break; fi
done
if [ -z "$GAME_DIR" ]; then echo "ERROR: Could not find ${BIN_NAME}" >&2; exit 1; fi
cd "$GAME_DIR" || exit 1
for GOV in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor; do
    echo performance > "$GOV" 2>/dev/null
done
# No log, unless there is an empty file "debug" in the game folder: then nbajam.log is written there, with a timing line every 2 seconds.
if [ -e "${GAME_DIR}/debug" ]; then LOG="${GAME_DIR}/nbajam.log"; PROFILE=1; else LOG=/dev/null; PROFILE=0; fi
echo "governor: $(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor 2>/dev/null)" > "$LOG"
echo "stack limit: $(ulimit -s), $(grep -E 'MemAvailable|MemFree' /proc/meminfo 2>/dev/null | head -1)" >> "$LOG"
# Sound: the stock sound setup, then the stock card "internal" (follows the volume knob).
[ -x /usr/bin/av_config_hp.sh ] && /usr/bin/av_config_hp.sh --set-playback internal >/dev/null 2>&1
amixer cset name='Playback Path' 'HP' >/dev/null 2>&1
AUDIODEV=internal; export AUDIODEV
HOLD=""; for P in $(fuser /dev/snd/pcmC*p 2>/dev/null); do case "$P" in *[!0-9]*) continue;; esac; HOLD="$HOLD $P($(cat /proc/$P/comm 2>/dev/null))"; done
echo "audio: /tmp/alsa_device.cfg = $(cat /tmp/alsa_device.cfg 2>/dev/null), AUDIODEV=$AUDIODEV, card held by:${HOLD:- nobody}" >> "$LOG"
echo "volume: mixer at $(amixer cget name='Master Playback Volume' 2>/dev/null | sed -n 's/.*: values=//p')" >> "$LOG"
# The graphics chip and the memory at full speed too, where the kernel scales them (a slow clock is a late picture);
# as they were again when the game ends, also when it is stopped (the trap: this script goes on after it).
trap : TERM INT HUP
CLOCKS=""
for D in /sys/class/devfreq/*; do
    [ -e "$D/governor" ] || continue
    WAS="$(cat "$D/governor" 2>/dev/null) $(cat "$D/cur_freq" 2>/dev/null)"
    CLOCKS="$CLOCKS $D=${WAS%% *}"
    echo performance > "$D/governor" 2>/dev/null
    echo "devfreq: ${D##*/}: $WAS -> $(cat "$D/governor" 2>/dev/null) $(cat "$D/cur_freq" 2>/dev/null)" >> "$LOG"
done
# NBA_THREADS=0 makes the YM2151 sound on the main thread; NBA_FRAMESKIP=0 draws every frame.
HOME="$GAME_DIR" \
NBA_PROFILE=$PROFILE \
    ./"$BIN_NAME" "$@" >> "$LOG" 2>&1
EXIT_CODE=$?
for D in $CLOCKS; do echo "${D##*=}" > "${D%=*}/governor" 2>/dev/null; done
echo "${BIN_NAME} exit code: $EXIT_CODE (128 + n: killed by signal n)" >> "$LOG"
unset BIN_NAME GAME_DIR DIR GOV LOG PROFILE HOLD P D WAS CLOCKS
exit "$EXIT_CODE"
