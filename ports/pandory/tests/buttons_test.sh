#!/bin/sh
# Host-native button test: every cabinet key goes through the app's own event loop and input code in a PC build
# (PANDORY_CABINET + NBA_TEST), with a stand-in machine instead of the emulated board (no ROMs), and what the board
# would get, the menu state and the quit path are checked.  Usage: sh ports/pandory/tests/buttons_test.sh
# Needs g++, SDL2 dev files, python3. Output: build/buttons_test/.
set -e
ROOT=$(cd "$(dirname "$0")/../../.." && pwd); HERE=$(cd "$(dirname "$0")" && pwd); OUT=$ROOT/build/buttons_test; mkdir -p "$OUT"
g++ -std=c++20 -I "$ROOT/src/app" "$HERE/keys_test.cpp" -o "$OUT/keys_test"
"$OUT/keys_test"
cc -O2 -c "$ROOT/src/third_party/miniz/miniz.c" -o "$OUT/miniz.o" 2>/dev/null
cd "$ROOT"
g++ -std=c++20 -O1 -DPANDORY_CABINET -DNBA_TEST $(sdl2-config --cflags) -Isrc/emu -Isrc/mame -Isrc/board -Isrc/app -Isrc/third_party/miniz -Isrc \
    src/app/*.cpp src/emu/emu.cpp src/mame/cpu/tms34010/tms34010.cpp src/mame/cpu/tms34010/34010dsm.cpp src/mame/cpu/m6809/m6809.cpp src/mame/cpu/m6809/6x09dasm.cpp src/mame/cpu/adsp2100/adsp2100.cpp src/mame/cpu/adsp2100/2100dasm.cpp src/mame/sound/okiadpcm.cpp \
    src/mame/ymfm/ymfm_opm.cpp src/mame/ymfm/ymfm_misc.cpp src/mame/ymfm/ymfm_adpcm.cpp src/mame/ymfm/ymfm_ssg.cpp src/board/*.cpp "$OUT/miniz.o" \
    -o "$OUT/nba_host" $(sdl2-config --libs) -ldl -lpthread 2>"$OUT/cc.log" || { grep -m10 error "$OUT/cc.log"; exit 1; }
python3 -I "$HERE/check_buttons.py" "$OUT"
