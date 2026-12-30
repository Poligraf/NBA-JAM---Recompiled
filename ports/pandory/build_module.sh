#!/bin/bash
# build_module.sh - translate a game's program, from your own ROMs, into the Pandory DX module recomp/<game>.so.
# The game runs that code instead of interpreting it. Run on the PC; needs g++, make and the same compiler as build.sh.
#
#   bash ports/pandory/build_module.sh --roms <folder with the zips> --gcc <gcc13 folder> [--sdk /opt/pandorydx]
#        [--game nbajam] [--out build/module]
#
# The result, <out>/recomp/<game>.so, goes to pandory/nbajam/recomp/ on the card. It and everything under <out> is made
# from your ROMs: keep it for yourself, never commit or publish it. The ROMs are only read.
set -e
ROOT=$(dirname "$(dirname "$(dirname "$(realpath "$0")")")")
SDK=/opt/pandorydx GCC= ROMS= GAME=nbajam OUT=
while [ $# -gt 0 ]; do
	case $1 in
		--roms) ROMS=$2 ;; --gcc) GCC=$2 ;; --sdk) SDK=$2 ;; --game) GAME=$2 ;; --out) OUT=$2 ;;
		*) echo "unknown option $1" >&2; exit 1 ;;
	esac
	shift 2
done
[ -d "$ROMS" ] && [ -d "$GCC" ] || { echo "usage: build_module.sh --roms <folder> --gcc <gcc13 folder> [--sdk] [--game] [--out]" >&2; exit 1; }
ROMS=$(realpath "$ROMS"); GCC=$(realpath "$GCC"); OUT=$(realpath -m "${OUT:-$ROOT/build/module}")
JOBS=$(nproc 2>/dev/null || echo 4)
# one compile can need 450 MB: no more at once than fit in the free memory (WSL gets only half of the PC's)
MEM=$(awk '/^MemAvailable:/ {print int($2 / 1024 / 600)}' /proc/meminfo 2>/dev/null); MEM=${MEM:-$JOBS}; [ "$MEM" -ge 1 ] || MEM=1
[ "$JOBS" -le "$MEM" ] || JOBS=$MEM
export JOBS
cd "$ROOT"

echo "== translator (PC build)"
make -s -j"$JOBS" BUILD="$OUT/host" CXXFLAGS="-std=c++20 -O2 -Wno-deprecated-declarations" \
	"$OUT/host/libcore.a" "$OUT/host/miniz.o" "$OUT/host/nbarecomp" "$OUT/host/cattest"
mkdir -p "$OUT/app/recomp" "$OUT/sdk" "$OUT/recomp" "$OUT/run"
ln -sfn "$ROMS" "$OUT/app/roms"
cp src/recomp/rc_abi.h src/recomp/rc_module.h src/mame/cpu/tms34010/34010macros.h "$OUT/sdk/"

translate() { # output .so, compiler command, miss files...
	so=$1; cxx=$2; shift 2
	rm -rf "$OUT/gen"; mkdir -p "$OUT/gen"
	"$OUT/host/nbarecomp" "$OUT/app" "$GAME" "$OUT/gen" "$@"
	bash tools/recomp/build_module.sh "$OUT/gen" "$GAME" "$OUT/sdk" "$so" "$cxx" >/dev/null
}
run() { RCMOD=$1 MISSOUT=$2 HASHES=$3 EVERY=1000000 "$OUT/host/cattest" "$OUT/app" "$GAME" 6000 "$OUT/run/frame" >/dev/null; }

# first pass on the PC: a scripted game finds the addresses the ROM scan missed
echo "== first pass (PC)"
rm -f "$OUT/run/miss"
translate "$OUT/run/pc.so" g++
run "$OUT/run/pc.so" "$OUT/run/miss" "$OUT/run/translated.hash"
MISS=(); [ -s "$OUT/run/miss" ] && MISS=("$OUT/run/miss")
translate "$OUT/run/pc.so" g++ "${MISS[@]}"
run "$OUT/run/pc.so" /dev/null "$OUT/run/translated.hash"
env -u RCMOD -u MISSOUT HASHES="$OUT/run/interpreted.hash" EVERY=1000000 "$OUT/host/cattest" "$OUT/app" "$GAME" 6000 "$OUT/run/frame" >/dev/null
cmp "$OUT/run/translated.hash" "$OUT/run/interpreted.hash" || { echo "the translated game differs from the interpreted one" >&2; exit 1; }
echo "   6000 frames identical to the interpreter"

echo "== module for the Pandory DX"
SR=$SDK/existing_toolchain_gcc_6.3.1_linaro/arm-linux-gnueabihf/libc
export PATH="$GCC/usr/bin:$PATH"
[ -d "$GCC/host-lib" ] && export LD_LIBRARY_PATH="$GCC/host-lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
GX=$(dirname "$(arm-linux-gnueabihf-gcc -print-file-name=include)")
# the module is plain C inside (no C++ library), built against the device-era glibc headers and libraries
ARM="arm-linux-gnueabihf-g++ --sysroot=$SR -nostdinc -nostdinc++ -nostdlib++ -mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard \
-isystem $GX/include -isystem $GX/include-fixed -isystem $SR/usr/include -B$SR/usr/lib/ -L$SR/usr/lib -L$SR/lib -static-libgcc"
translate "$OUT/recomp/$GAME.so" "$ARM" "${MISS[@]}"
arm-linux-gnueabihf-strip "$OUT/recomp/$GAME.so"
echo "Done: $OUT/recomp/$GAME.so"
