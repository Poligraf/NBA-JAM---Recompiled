#!/bin/bash
# Run by windows.ps1 inside WSL: the kit is copied into the Linux side (building on the Windows drive is many times slower),
# built there, the result copied back beside the kit, and the copy in WSL removed again.
#   windows-run.sh WINDOWS_KIT_FOLDER ROM_FOLDER [build-modules.sh options]   (folders as WSL paths, /mnt/c/...)
set -u
WINKIT="$1"; ROMS="$2"; shift 2
KIT="${NBAJAM_WSL_HOME:-$HOME}/nbajam-module-builder"

finish() {
    # also after an error or Ctrl+C: what was built goes to Windows, and nothing of the build stays in WSL
    trap '' INT TERM HUP
    if [ -d "$KIT/output" ]; then
        mkdir -p "$WINKIT/output"
        [ -d "$KIT/output/pandory" ] && { echo; echo "Copying the modules back to Windows ($WINKIT/output) ..."; cp -r "$KIT/output/pandory" "$WINKIT/output/"; }
        [ -d "$KIT/output/logs" ] && cp -r "$KIT/output/logs" "$WINKIT/output/"
    fi
    echo "Removing the build files ..."
    rm -rf "$KIT"
}
trap finish EXIT
trap 'exit 130' INT TERM HUP

echo "Copying the builder into WSL ($KIT) ..."
rm -rf "$KIT"; mkdir -p "$KIT" || exit 1
for item in source sdk build-modules.sh README.txt; do
    [ -e "$WINKIT/$item" ] && { cp -r "$WINKIT/$item" "$KIT/" || { echo "the copy failed: is the disk full?"; exit 1; }; }
done
# a zip unpacked by Windows has lost the executable bits and the line ends must be LF
chmod +x "$KIT/build-modules.sh"
find "$KIT/sdk/gcc13" -type f \( -path '*/bin/*' -o -path '*/libexec/*' -o -name 'ld-linux*' \) -exec chmod +x {} + 2>/dev/null
find "$KIT/source" "$KIT/build-modules.sh" -type f \( -name '*.sh' -o -name 'Makefile' \) -exec sed -i 's/\r$//' {} + 2>/dev/null
echo
NBAJAM_FROM_WINDOWS=1 "$KIT/build-modules.sh" "$ROMS" "$@"
