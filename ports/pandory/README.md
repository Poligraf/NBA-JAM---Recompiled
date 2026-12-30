# NBA Jam Recomp for the Pandory DX (test build)

Upstream: https://github.com/PocketLucho/NBA-JAM---Recompiled, commit **1ef95ecf784db1df667c02850ff082843e52ea9b**
(2026-12-04). `nbajam-pandory.patch` applies to exactly that tree.

Built with GCC 13.3 and a static libstdc++ 13.3 made against the device's glibc 2.26 (the project is C++20), against
SDL 2.0.7 headers and the device's own libSDL2. Only SDL, libc, libm and pthread are needed on the device.

Needs: the pandorydx-toolchain checkout, a GCC 13.3 ARM cross compiler, libstdc++ 13.3 built against the device glibc
(the cps2recomp port's `cxxrt.sh`), SDL 2.0.7 headers, and optionally the PGO profile (only valid for GCC 13.3 and this core).

    sh ports/pandory/build.sh --sdk /opt/pandorydx --gcc <gcc13 folder> --cxxrt <cxxrt> --sdl2 <SDL-2.0.7>/include \
        --profile <unpacked nbajam-pgo-profile>          # build + dist/nbajam.zip

Tests (host PC, SDL2 and g++ only, no ROMs): `sh ports/pandory/tests/buttons_test.sh`.

Changes (all behind `PANDORY_CABINET`, defined by `CMakeLists.txt`; the upstream Makefile builds are unchanged):
* `src/app/main.cpp`: the cabinet's keys as the defaults (1st player arrows + A B C, Start 1, coin I; 2nd player PageUp/PageDown/
  Home/End + K L M, Start 2, coin 9; the service key moves to 0), menu and quit chords, the Start filter, A/K = OK and B/L = back in
  the menus, D/E = tabs (`pandory_keys.h`), frame skip, 16-bit audio with retries, OpenGL ES 2.0 context (the Mali-400 has no desktop GL), `NBA_PROFILE=1` timing line,
  a stand-in for `SDL_GetPreferredLocales` (SDL 2.0.14).
* `src/app/app.h`: fullscreen, sharp shader and no integer scaling by default; includes `pandory_sdl207compat.h`
  (controller button names and `SDL_Locale`, newer than SDL 2.0.7).
* `CMakeLists.txt`, `ports/pandory/`: build, launcher and notes.

* `src/board/williams_adpcm.{h,cpp}`, `src/board/audio.h`: the YM2151 sample generation runs on a worker thread (default on
  with `PANDORY_CABINET`; `NBA_THREADS=0/1` overrides). The main thread keeps the real chip (writes, status, timers, IRQ) and sends
  the same writes and sample counts, in order, to a second chip on the worker; the samples come back two frames later through a
  ring. `NBA_YMHASH=<count>` hashes the first samples delivered (shown in the test tool's status line): the hash is the same
  with and without the thread (checked, 300000 samples), as is the game state.
* `ports/pandory/pgo.sh`, `pgo_shim.c`, `CMakeLists.txt` (`NBA_PGO=GEN/USE`): profile-guided build. The profile comes from the test
  tool run under qemu for 1800 frames of NBA Jam Tournament Edition (boot, join, play); `.gcda` files are copied next to the
  program's objects. libgcov of the Ubuntu cross compiler needs `__fcntl_time64`, which `pgo_shim.c` supplies.

The static recompiler (`tools/recomp`) needs a compiler and the ROMs: it is not part of the device package.

Added after the first test build: `pandory_keys.h` (chords, Start filter), S16 audio (the box's `internal` PCM turns float into
static), frame skip (`NBA_FRAMESKIP=0` off), `display:` / `video:` / `key:` / `audio:` log lines, `NBA_SCALE`, no second log file,
a `mediump` fallback in the shaders (the Mali-400 has no `highp` in fragment shaders), P no longer pauses (it is player 2's button 6).

## Translated program module (speed)

`build_module.sh` translates a game's TMS34010 program from your own ROMs into `recomp/<game>.so`, which the game loads instead
of interpreting that code:

```sh
bash ports/pandory/build_module.sh --roms <folder with the zips> --gcc <gcc13 folder> --sdk /opt/pandorydx
```

It builds the translator for the PC, plays 6000 scripted frames to find missed addresses, checks that those frames are identical to
the interpreter's, and compiles the module in `build/module/recomp/`. Copy it to `pandory/nbajam/recomp/` on the card. The module
and the generated C++ come from the ROMs: never commit or publish them.

## Sound board on its own core

NBA Jam and T.E. never read anything back from the sound board, so it runs a frame behind on its own thread, from time-stamped
commands (`williams_adpcm_runner`). `NBA_SOUND_THREAD=0` runs the same work on the main thread. The samples are the same:

```sh
g++ -std=c++20 -O2 -w -Isrc/emu -Isrc/mame -Isrc/board -Isrc ports/pandory/tests/sound_thread_test.cpp src/emu/emu.cpp \
  src/mame/cpu/m6809/m6809.cpp src/mame/cpu/m6809/6x09dasm.cpp src/mame/sound/okiadpcm.cpp src/mame/ymfm/ymfm_*.cpp \
  src/board/williams_adpcm.cpp -lpthread -o /tmp/sound_thread_test && /tmp/sound_thread_test
```

A picture that the frame skip leaves out is not composed either (`arcade_machine::set_drawing`).

## Module builder kits (for users)

`ports/pandory/kit/make-kit.sh <sdk folder with gcc13/ and pandorydx/> [out]` makes `nbajam-module-builder-linux.tar.gz` and
`nbajam-module-builder-windows.zip`: the committed source, the GCC 13.3 ARM compiler and the device sysroot, and `build-modules.sh`.
The user points it at a ROM folder and gets `output/pandory/nbajam/recomp/<game>.so`. Each module is checked on the PC (6000 frames
identical to the interpreter) before it is kept. The Windows kit runs the same builder in WSL (Ubuntu 24.04): `builder/windows.ps1`
and `windows-run.sh`; a Mac kit is not made. Never put the kits' output in a release: it comes from the user's ROMs.

## Emulation and drawing on two cores

The board runs on its own thread (`pandory_worker.h`). When drawing a picture would run into the next frame's time, that frame is started
at once and the picture is drawn meanwhile; the boards compose into a second buffer, so the picture being drawn never changes.
`NBA_OVERLAP=0` turns it off. The log is written by a thread too (`pandory_log.h`): the card makes every write wait.
Tests: `ports/pandory/tests/overlap_test.sh <folder with nbajam.zip>` (same frames with and without, race detector, one core, quitting) and
`fastdiv_test.cpp` (the clock's 64-bit divisions).

New profile for the build: configure with `-DNBA_PGO=GEN`, build `cattest`, run it under qemu-arm with `NBA_SOUND_THREAD=1 NBA_THREADS=1`
(3200 frames of NBA Jam, 8 minutes), and give build.sh a folder with the `.gcda` files under `CMakeFiles/NBAJamRecomp.dir/`.
