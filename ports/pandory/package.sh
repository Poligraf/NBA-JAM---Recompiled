#!/bin/sh
# Stage build/pandory/bin/NBAJamRecomp into dist/nbajam.zip (extract onto the root of the card).
set -e
ROOT=$(cd "$(dirname "$0")/../.." && pwd); S=$ROOT/build/stage; G=$S/nbajam/pandory/nbajam
rm -rf "$S"; mkdir -p "$G/roms" "$G/licenses" "$S/nbajam/roms_pandory/scripts" "$ROOT/dist"
cp "$ROOT/build/pandory/bin/NBAJamRecomp" "$G/"
cp "$ROOT/ports/pandory/README.device.txt" "$G/README.txt"
cp "$ROOT/LICENSE" "$G/LICENSE.txt"
cp "$ROOT/src/third_party/miniz/LICENSE" "$G/licenses/miniz.txt"
cp "$ROOT"/src/third_party/fonts/OFL-*.txt "$G/licenses/"
cp "$ROOT/ports/pandory/licenses.txt" "$G/licenses/emulation-cores.txt"
printf 'Copy your NBA Jam / NBA Hangtime ROM zips into this folder. See ../README.txt\n' > "$G/roms/PUT_ROMS_HERE.txt"
cp "$ROOT/ports/pandory/nbajam.sh" "$S/nbajam/roms_pandory/scripts/"
chmod 755 "$G/NBAJamRecomp" "$S/nbajam/roms_pandory/scripts/nbajam.sh"
rm -f "$ROOT/dist/nbajam.zip"
(cd "$S" && zip -q -r -X "$ROOT/dist/nbajam.zip" nbajam)
echo "dist/nbajam.zip"
