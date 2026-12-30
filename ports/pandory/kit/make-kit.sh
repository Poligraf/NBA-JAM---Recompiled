#!/bin/sh
# make-kit.sh - assemble the module-builder kits (dist/nbajam-module-builder-linux.tar.gz and -windows.zip) from the committed source.
#   sh ports/pandory/kit/make-kit.sh <folder with gcc13/ and pandorydx/ (the cps2 kit's sdk/)> [output folder]
# The kit holds source, the GCC 13.3 ARM compiler and the device sysroot's headers and libraries: no game data, no binaries of the game.
set -e
ROOT=$(cd "$(dirname "$0")/../../.." && pwd); SDKIN=$(cd "${1:?usage: make-kit.sh <sdk folder> [out]}" && pwd); OUT=$(mkdir -p "${2:-$ROOT/dist}" && cd "${2:-$ROOT/dist}" && pwd)
[ -d "$SDKIN/gcc13/usr/bin" ] && [ -d "$SDKIN/pandorydx/existing_toolchain_gcc_6.3.1_linaro/arm-linux-gnueabihf/libc" ] || { echo "not an sdk folder: $SDKIN" >&2; exit 1; }
S=$(mktemp -d); trap 'rm -rf "$S"' EXIT
K=$S/nbajam-module-builder; mkdir -p "$K/source" "$K/sdk/pandorydx/existing_toolchain_gcc_6.3.1_linaro/arm-linux-gnueabihf"
(cd "$ROOT" && git archive HEAD src tools/recomp tools/headless/cattest.cpp Makefile LICENSE ports/pandory/build_module.sh) | tar x -C "$K/source"
cp -a "$SDKIN/gcc13" "$K/sdk/"
cp -a "$SDKIN/pandorydx/existing_toolchain_gcc_6.3.1_linaro/arm-linux-gnueabihf/libc" "$K/sdk/pandorydx/existing_toolchain_gcc_6.3.1_linaro/arm-linux-gnueabihf/"
# linux/netfilter*: the module does not use them, and their names differ only by case (xt_mark.h, xt_MARK.h), which Windows cannot unpack
find "$K/sdk/pandorydx" -type d -path '*/usr/include/linux/netfilter*' -prune -exec rm -rf {} +
cp "$ROOT/ports/pandory/kit/build-modules.sh" "$ROOT/ports/pandory/kit/README.txt" "$K/"
chmod 755 "$K/build-modules.sh"
find "$K" -name '*.rej' -o -name '*.orig' -o -name '__pycache__' | grep . && { echo "leftovers in the kit" >&2; exit 1; } || true
(cd "$S" && tar czf "$OUT/nbajam-module-builder-linux.tar.gz" nbajam-module-builder)
# Windows: the same kit with the links made into copies (a zip unpacked by Windows has no links), CRLF on what the user reads
W=$S/win; mkdir -p "$W"; cp -rL "$K" "$W/"; WK=$W/nbajam-module-builder; mkdir "$WK/builder"
B=$ROOT/ports/pandory/kit
cp "$B/windows.ps1" "$B/windows-run.sh" "$WK/builder/"
sed 's/\r*$/\r/' "$B/Build NBA Jam modules (Windows).bat" > "$WK/Build NBA Jam modules (Windows).bat"
sed 's/\r*$/\r/' "$B/README-windows.txt" > "$WK/README.txt"
find "$WK" -name '*.rej' -o -name '*.orig' -o -name '__pycache__' | grep . && { echo "leftovers in the Windows kit" >&2; exit 1; } || true
# Windows is not case-sensitive: no two names may differ only by case
if find "$WK" | sed 's|^.*/nbajam-module-builder/||' | sort -f | uniq -di | grep .; then echo "names that differ only by case (above)" >&2; exit 1; fi
rm -f "$OUT/nbajam-module-builder-windows.zip"; (cd "$W" && zip -q -r -X "$OUT/nbajam-module-builder-windows.zip" nbajam-module-builder)
echo "$OUT/nbajam-module-builder-linux.tar.gz"; echo "$OUT/nbajam-module-builder-windows.zip"
