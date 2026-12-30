#!/bin/bash
# Translates your NBA Jam / NBA Hangtime ROMs into speed modules for the Pandory DX.
#   ./build-modules.sh                      asks for the folder with your ROM sets
#   ./build-modules.sh /path/to/roms        uses that folder
#   ./build-modules.sh /path/to/roms --list only says which games are there
# The result is output/pandory/nbajam/recomp/: copy output/pandory to the root of the Pandory's USB stick or SD card.
set -u
KIT="$(cd "$(dirname "$0")" && pwd)"
cd "$KIT" || exit 1
SRC=$KIT/source SDK=$KIT/sdk WORK=$KIT/work OUT=$KIT/output
GAMES="nbajam nbajamte nbajamse nbahangt nbamht"
YES=0 LIST=0 ARGS=()
for a in "$@"; do case "$a" in --yes) YES=1 ;; --list) LIST=1 ;; *) ARGS+=("$a") ;; esac; done

echo "== NBA Jam module builder for the Pandory DX =="
echo

# 1. this computer: a 64-bit PC with a recent Linux (the compiler in sdk/ needs glibc 2.38)
[ "$(uname -m)" = x86_64 ] || { echo "This builder runs on a 64-bit PC (x86_64); this is $(uname -m)."; exit 1; }
GLIBC="$(ldd --version 2>/dev/null | head -1 | grep -oE '[0-9]+\.[0-9]+$')"
if [ -n "$GLIBC" ] && [ "$(printf '%s\n2.38\n' "$GLIBC" | sort -V | head -1)" != 2.38 ]; then
    echo "This Linux is too old for the builder's compiler (glibc $GLIBC; it needs 2.38 or newer:"
    echo "Ubuntu 24.04, Debian 13, Fedora 39, Arch / Manjaro or newer)."; exit 1
fi

# 2. the two tools it uses from the system
missing=()
for c in g++ make; do command -v "$c" >/dev/null 2>&1 || missing+=("$c"); done
if [ ${#missing[@]} -gt 0 ]; then
    if   command -v pacman  >/dev/null 2>&1; then INSTALL="sudo pacman -S --needed --noconfirm base-devel"
    elif command -v apt-get >/dev/null 2>&1; then INSTALL="sudo apt-get update && sudo apt-get install -y build-essential"
    elif command -v dnf     >/dev/null 2>&1; then INSTALL="sudo dnf install -y gcc-c++ make"
    elif command -v zypper  >/dev/null 2>&1; then INSTALL="sudo zypper install -y gcc-c++ make"
    else INSTALL=""; fi
    echo "Tools the builder needs are not installed: ${missing[*]}"
    [ -n "$INSTALL" ] || { echo "Please install a C++ compiler (g++ 11 or newer) and make."; exit 1; }
    echo "They can be installed with:"; echo "  $INSTALL"
    if [ "$YES" = 1 ]; then answer=y; else read -r -p "Install them now? (your password may be asked) [Y/n] " answer; fi
    case "${answer:-y}" in [Nn]*) echo "Nothing built."; exit 1 ;; esac
    bash -c "$INSTALL" || { echo "The install did not work; nothing built."; exit 1; }
    echo
fi

# 3. the ROM folder
if [ ${#ARGS[@]} -eq 0 ]; then
    ROMS=""
    if [ -n "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ] && command -v zenity >/dev/null 2>&1; then
        ROMS="$(zenity --file-selection --directory --title='The folder with your NBA Jam ROM sets (zips)' 2>/dev/null)"
    elif [ -n "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ] && command -v kdialog >/dev/null 2>&1; then
        ROMS="$(kdialog --getexistingdirectory "$HOME" --title 'The folder with your NBA Jam ROM sets (zips)' 2>/dev/null)"
    fi
    if [ -z "$ROMS" ]; then
        echo "Which folder are your ROM sets in? (type it, or drag the folder into this window, then press Enter)"
        read -r ROMS
        ROMS="${ROMS%\'}"; ROMS="${ROMS#\'}"; ROMS="${ROMS%\"}"; ROMS="${ROMS#\"}"; ROMS="${ROMS%"${ROMS##*[![:space:]]}"}"
    fi
    ARGS=("$ROMS")
fi
ROMS="${ARGS[0]}"
[ -d "$ROMS" ] || { echo "Not a folder: $ROMS"; exit 1; }
ROMS="$(cd "$ROMS" && pwd)"
echo "ROM folder: $ROMS  (only read, never changed)"
echo

# 4. clean-up: also after a failure, Ctrl+C or a closed window
CH="" STOPPED=0 CUR=""
cleanup() {
    trap '' INT TERM HUP
    [ -n "$CH" ] && { kill -TERM -- "-$CH" 2>/dev/null; sleep 1; kill -KILL -- "-$CH" 2>/dev/null; }
    rm -rf "$WORK"
    [ "$STOPPED" = 1 ] && [ -n "$CUR" ] && rm -f "$OUT/logs/$CUR.log"   # the half-built game's log
    for g in $GAMES; do [ -f "$OUT/logs/$g.log" ] && [ -f "$OUT/pandory/nbajam/recomp/$g.so" ] && rm -f "$OUT/logs/$g.log"; done
    rmdir "$OUT/logs" 2>/dev/null
    find "$SRC" -name '__pycache__' -prune -exec rm -rf {} + 2>/dev/null
}
trap cleanup EXIT
trap 'echo; echo "Stopped."; STOPPED=1; exit 130' INT TERM HUP
run() { setsid "$@" & CH=$!; wait "$CH"; local rc=$?; CH=""; return $rc; }   # own session: a stop reaches the compiler too

rm -rf "$WORK"; mkdir -p "$WORK/out" "$OUT/logs" "$OUT/pandory/nbajam/recomp"

# 5. the translator, and which games are in the folder
echo "Preparing the translator (a minute) ..."
run bash -c "cd '$SRC' && make -s -j\$(nproc) BUILD='$WORK/out/host' CXXFLAGS='-std=c++20 -O2 -w' '$WORK/out/host/libcore.a' '$WORK/out/host/miniz.o' '$WORK/out/host/cattest' >'$WORK/prep.log' 2>&1" \
    || { echo "The translator did not build. Send $WORK/prep.log (kept) and this window's text."; trap - EXIT; exit 1; }
mkdir -p "$WORK/out/app"; ln -sfn "$ROMS" "$WORK/out/app/roms"
FOUND=()
echo "Games in your folder:"
for g in $GAMES; do
    line="$("$WORK/out/host/cattest" "$WORK/out/app" "$g" 0 "$WORK/out/probe" 2>&1 | head -1)"
    if [ "$line" = "available=1 " ] || [ "${line#available=1}" != "$line" ]; then FOUND+=("$g"); echo "  $g: complete"
    else echo "  $g: not found (a complete set is needed)"; fi
done
rm -f "$WORK"/out/probe*
if [ ${#FOUND[@]} -eq 0 ]; then
    echo; echo "None of the supported games is complete in that folder. It needs the MAME ROM zip of the game"
    echo "(nbajam.zip, nbajamte.zip, nbahangt.zip, nbamht.zip) or the public source repositories' zips (see the README)."
    exit 1
fi
[ "$LIST" = 1 ] && exit 0
echo

# 6. one module per game; a game that fails does not stop the others
n=0 ok=0 bad=()
for g in "${FOUND[@]}"; do
    n=$((n + 1)); printf '[%d of %d] %s ... working (a few minutes)\n' "$n" "${#FOUND[@]}" "$g"
    start=$(date +%s); CUR=$g
    if run bash "$SRC/ports/pandory/build_module.sh" --roms "$ROMS" --gcc "$SDK/gcc13" --sdk "$SDK/pandorydx" --game "$g" --out "$WORK/out" >"$OUT/logs/$g.log" 2>&1 \
       && [ -f "$WORK/out/recomp/$g.so" ]; then
        cp "$WORK/out/recomp/$g.so" "$OUT/pandory/nbajam/recomp/$g.so"; ok=$((ok + 1))
        printf '    done in %d s: output/pandory/nbajam/recomp/%s.so\n' $(( $(date +%s) - start )) "$g"
    else
        bad+=("$g"); echo "    FAILED. The log is output/logs/$g.log (send it); the game itself still plays, without the module."
    fi
done

echo
if [ "$ok" -gt 0 ]; then
    printf '%s\n' "Modules built for: $(cd "$OUT/pandory/nbajam/recomp" && ls *.so | sed 's/\.so$//' | tr '\n' ' ')" > "$OUT/pandory/nbajam/recomp/MODULES.txt"
    # (from Windows this copy in WSL is about to go: windows.ps1 names the right folder)
    [ -n "${NBAJAM_FROM_WINDOWS:-}" ] || echo "Done. Copy the folder   $OUT/pandory   to the root of the Pandory's USB stick or SD card (it merges with what is there)."
    echo "The game's log (nbajam.log) then says  recomp <game>: attached."
fi
[ ${#bad[@]} -gt 0 ] && echo "Not built: ${bad[*]}"
[ "$ok" -gt 0 ] || exit 1
exit 0
