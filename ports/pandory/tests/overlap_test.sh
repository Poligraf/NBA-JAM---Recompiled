#!/bin/bash
# The board on its own core, with the next frame started while a picture is drawn: the real game, played by a script in a PC build of
# the app. Every frame's memory (and picture, when composed) must be the same as with everything in turn, and a picture must not
# change while it is drawn.   bash ports/pandory/tests/overlap_test.sh <folder with nbajam.zip> [frames]
set -e
ROOT=$(cd "$(dirname "$0")/../../.." && pwd); ROMS=$(realpath "${1:?folder with nbajam.zip}"); N=${2:-2500}; OUT=${OUT:-$ROOT/build/overlap_test}; mkdir -p "$OUT"; cd "$ROOT"
[ -f "$OUT/miniz.o" ] || cc -O2 -c src/third_party/miniz/miniz.c -o "$OUT/miniz.o" 2>/dev/null
SRC="$(ls src/app/*.cpp) src/emu/emu.cpp src/mame/cpu/tms34010/tms34010.cpp src/mame/cpu/tms34010/34010dsm.cpp src/mame/cpu/m6809/m6809.cpp src/mame/cpu/m6809/6x09dasm.cpp src/mame/cpu/adsp2100/adsp2100.cpp src/mame/cpu/adsp2100/2100dasm.cpp src/mame/sound/okiadpcm.cpp src/mame/ymfm/ymfm_opm.cpp src/mame/ymfm/ymfm_misc.cpp src/mame/ymfm/ymfm_adpcm.cpp src/mame/ymfm/ymfm_ssg.cpp $(ls src/board/*.cpp)"
build() { # name, flags
	n=$1; shift; mkdir -p "$OUT/$n/o"
	for f in $SRC; do echo "$f"; done | xargs -P 8 -I{} sh -c 'g++ -std=c++20 -w '"$*"' -DPANDORY_CABINET -DNBA_TEST -DEMU_FASTDIV $(sdl2-config --cflags) -Isrc/emu -Isrc/mame -Isrc/board -Isrc/app -Isrc/third_party/miniz -Isrc -c {} -o "'"$OUT/$n/o"'/$(basename {} .cpp).o"'
	g++ "$@" "$OUT/$n"/o/*.o "$OUT/miniz.o" -o "$OUT/$n/nba" $(sdl2-config --libs) -ldl -lpthread; }
run() { # dir, build, frames, command prefix, env...
	d=$OUT/run_$1; b=$2; n=$3; pre=$4; shift 4; rm -rf "$d"; mkdir -p "$d"; cp "$OUT/$b/nba" "$d/"; ln -s "$ROMS" "$d/roms"
	env SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy SDL_RENDER_DRIVER=software NBA_TEST_FRAMES=$n NBA_TEST_HASH="$d/hash" NBA_PROFILE=1 "$@" timeout 100 $pre "$d/nba" --game nbajam > "$d/log" 2>&1; echo "exit $?" >> "$d/log"; }
build fast -O2 & build tsan -O1 -g -fsanitize=thread & wait
run ref fast $N "" NBA_OVERLAP=0 NBA_FRAMESKIP=0 NBA_TEST_HZ=1000 &
run overlap fast $N "" NBA_TEST_HZ=1000 NBA_FRAMESKIP=0 & run slowdraw fast $N "" NBA_TEST_HZ=1000 NBA_TEST_DRAW_MS=8 &
run slowemu fast 1500 "" NBA_TEST_HZ=1000 NBA_TEST_EMU_MS=12 & run onecore fast $N "taskset -c 0" NBA_TEST_HZ=1000 &
printf 'deadlock:libdbus\n' > "$OUT/supp"   # the PC's own libdbus, not the game
run tsan tsan 500 "" TSAN_OPTIONS="suppressions=$OUT/supp" NBA_TEST_HZ=1000 NBA_TEST_DRAW_MS=2 &
run tsanslow tsan 450 "" TSAN_OPTIONS="suppressions=$OUT/supp" NBA_TEST_HZ=1000 NBA_TEST_EMU_MS=15 & wait
bad=0
for r in overlap slowdraw slowemu onecore tsan tsanslow; do
	d=$OUT/run_$r
	msg=$(python3 -I - "$OUT/run_ref/hash" "$d/hash" <<'PY'
import sys
a,b=[[l.split() for l in open(f)] for f in sys.argv[1:3]]
n=min(len(a),len(b)); same=n>400 and all(x[:2]==y[:2] and (y[2]=='0'*16 or x[2]==y[2]) for x,y in zip(a,b))
print('same' if same else 'DIFFERENT', n, 'frames,', sum(y[2]!='0'*16 for y in b), 'composed')
PY
)
	torn=$(grep -c FAIL "$d/log" || true); race=$(grep -c "WARNING: ThreadSanitizer" "$d/log" || true); ahead=$(grep -o "[0-9]* started during" "$d/log" | awk '{s+=$1} END{print s+0}')
	echo "$r: $msg, $ahead started during drawing, torn pictures $torn, races $race, $(tail -1 "$d/log")"
	case "$msg" in same*) ;; *) bad=1;; esac; [ "$torn$race" = 00 ] && [ "$(tail -1 "$d/log")" = "exit 0" ] || bad=1
done
q=0; for i in $(seq 1 30); do run quit$((i % 6)) fast $((20 + i * 7)) "" NBA_TEST_HZ=1000 NBA_TEST_DRAW_MS=$((i % 5)) & [ $((i % 6)) = 5 ] && { wait; for k in 0 1 2 3 4 5; do [ -f "$OUT/run_quit$k/log" ] && { grep -q "^exit 0" "$OUT/run_quit$k/log" || q=$((q + 1)); }; done; }; done; wait
echo "30 quits in mid-game: $q bad"; [ $q = 0 ] || bad=1
[ $bad = 0 ] && echo "overlap test OK" || { echo "overlap test FAILED"; exit 1; }
