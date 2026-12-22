#!/bin/sh
# Profile-guided build of NBAJamRecomp for the Pandory DX.  Run from the source folder, with the same -D options as the normal
# build in $COMMON (toolchain file, SDK, SDL ...) and test ROMs in $ROMS (a folder with the zips, as roms/ is). Needs qemu-arm.
#   COMMON="-DCMAKE_TOOLCHAIN_FILE=... -DPANDORY_SDK=... " ROMS=/path/to/base GAME=nbajamte QEMU_LD=/path/with/device/libs sh ports/pandory/pgo.sh
set -e
: "${GAME:=nbajamte}" "${FRAMES:=3000}"
GEN=build-pgo-gen; USE=${USE:-build-pandory}
cmake -S . -B $GEN -G Ninja $COMMON -DCMAKE_BUILD_TYPE=Release -DNBA_PGO=GEN
cmake --build $GEN --target cattest
find $GEN -name '*.gcda' -delete
# the profile run: boot, error screen, join, play (the test tool presses buttons by itself)
qemu-arm -L "$QEMU_LD" -E LD_LIBRARY_PATH="$QEMU_LD" $GEN/bin/cattest "$ROMS" "$GAME" "$FRAMES" /tmp/pgo.ppm
cmake -S . -B $USE -G Ninja $COMMON -DCMAKE_BUILD_TYPE=Release -DNBA_PGO=USE
mkdir -p $USE/CMakeFiles/NBAJamRecomp.dir
(cd $GEN/CMakeFiles/nbacore.dir && find src -name '*.gcda') | while read f; do
    mkdir -p "$USE/CMakeFiles/NBAJamRecomp.dir/$(dirname "$f")"
    cp "$GEN/CMakeFiles/nbacore.dir/$f" "$USE/CMakeFiles/NBAJamRecomp.dir/$f"
done
cmake --build $USE
