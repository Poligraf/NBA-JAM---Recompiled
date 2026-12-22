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
# Test build: the log (with the timing line) is written to nbajam.log in the game folder.
# An empty file named "nolog" in the game folder turns it off.
if [ -e "${GAME_DIR}/nolog" ]; then LOG=/dev/null; else LOG="${GAME_DIR}/nbajam.log"; fi
echo "governor: $(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor 2>/dev/null)" > "$LOG"
echo "stack limit: $(ulimit -s), $(grep -E 'MemAvailable|MemFree' /proc/meminfo 2>/dev/null | head -1)" >> "$LOG"
# The volume knob: pandory_volume.sh sets the knob's level and follows the knob while the game runs
# (from the game folder, or a shared copy in <card>/pandory/). Without it, the game would play at full volume.
CARD="${GAME_DIR%%/pandory/*}"
set -- ./"$BIN_NAME" "$@"
for VOL in "${GAME_DIR}/pandory_volume.sh" "${CARD}/pandory/pandory_volume.sh"; do
    if [ -f "$VOL" ]; then set -- sh "$VOL" run "$@"; break; fi
done
echo "volume knob: $(od -An -tu1 -j11 -N1 /tmp/pipe1 2>/dev/null | tr -d ' \n'), mixer before: $(amixer cget name='Master Playback Volume' 2>/dev/null | sed -n 's/.*: values=//p')" >> "$LOG"
# NBA_THREADS=0 turns the sound thread off (the YM2151 is then made on the main thread, as in the original program)
HOME="$GAME_DIR" \
NBA_PROFILE=1 \
    "$@" >> "$LOG" 2>&1
EXIT_CODE=$?
echo "${BIN_NAME} exit code: $EXIT_CODE (128 + n: killed by signal n)" >> "$LOG"
# the game writes its own log (with the timing line) to nbajam_recomp.log: its last lines go into this log too
if [ "$LOG" != /dev/null ] && [ -f "${GAME_DIR}/nbajam_recomp.log" ]; then
    echo "--- last lines of nbajam_recomp.log ---" >> "$LOG"
    tail -n 60 "${GAME_DIR}/nbajam_recomp.log" >> "$LOG"
fi
unset BIN_NAME GAME_DIR DIR GOV LOG CARD VOL
exit "$EXIT_CODE"
