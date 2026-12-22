#!/bin/sh
# Build the device package: sh ports/pandory/build.sh [--sdk DIR] [--gcc DIR] [--cxxrt DIR] [--sdl2 DIR] [--profile DIR]
#   --gcc      folder of a GCC 13.3 ARM cross compiler laid out as usr/bin + host-lib (default: one on PATH)
#   --cxxrt    libstdc++ 13 built against the device's glibc (include/, lib/libstdc++.a)
#   --sdl2     SDL 2.0.7 headers (the folder with SDL.h)
#   --profile  unpacked PGO profile (the folder holding CMakeFiles/); left out: a build without profile
# Output: build/pandory/bin/NBAJamRecomp and dist/nbajam.zip
set -e
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
SDK=/opt/pandorydx; GCC=; CXXRT=; SDL=; PROF=
while [ $# -gt 1 ]; do
    case "$1" in --sdk) SDK=$2;; --gcc) GCC=$2;; --cxxrt) CXXRT=$2;; --sdl2) SDL=$2;; --profile) PROF=$2;; *) echo "unknown: $1" >&2; exit 2;; esac
    shift 2
done
[ -n "$CXXRT" ] && [ -n "$SDL" ] || { echo "--cxxrt and --sdl2 are needed" >&2; exit 2; }
if [ -n "$GCC" ]; then PATH="$GCC/usr/bin:$PATH"; LD_LIBRARY_PATH="$GCC/host-lib"; export PATH LD_LIBRARY_PATH; fi
B=$ROOT/build/pandory
rm -rf "$B"
if [ -n "$PROF" ]; then mkdir -p "$B"; cp -r "$PROF/CMakeFiles" "$B/"; USE=USE; else USE=OFF; fi
cmake -S "$ROOT" -B "$B" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$ROOT/ports/pandory/gcc13_armhf.cmake" -DPANDORY_SDK="$SDK" \
    -DPANDORY_CXXRT="$CXXRT" -DCMAKE_BUILD_TYPE=Release -DNBA_PGO=$USE -DNBA_SDL2_INCLUDE="$SDL" \
    -DNBA_SDL2_LIBRARY="$SDK/libraries_from_pandoradx/libSDL2-2.0.so.0"
cmake --build "$B" --target NBAJamRecomp
sh "$ROOT/ports/pandory/package.sh"
