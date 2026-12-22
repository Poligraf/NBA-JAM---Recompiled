# NBA Jam Recomp for the Pandory DX (test build)

Upstream: https://github.com/PocketLucho/NBA-JAM---Recompiled, commit **1ef95ecf784db1df667c02850ff082843e52ea9b**
(2026-12-04). `nbajam-pandory.patch` applies to exactly that tree.

Built with GCC 13.3 and a static libstdc++ 13.3 made against the device's glibc 2.26 (the project is C++20), against
SDL 2.0.7 headers and the device's own libSDL2. Only SDL, libc, libm and pthread are needed on the device.

    # toolchain: clone Poligraf/pandorydx-toolchain, build the libstdc++ with a script like the Jazz² port's cxxrt.sh and use
    # its gcc13_armhf.cmake (-DPANDORY_SDK=<clone> -DPANDORY_CXXRT=<libstdc++ install>)
    cmake -S . -B build-pandory -G Ninja -DCMAKE_TOOLCHAIN_FILE=<gcc13_armhf.cmake> -DPANDORY_SDK=<clone> \
      -DPANDORY_CXXRT=<cxxrt> -DCMAKE_BUILD_TYPE=Release -DNBA_SDL2_INCLUDE=<SDL 2.0.7>/include -DNBA_SDL2_LIBRARY=<device libSDL2-2.0.so.0>
    cmake --build build-pandory                       # bin/NBAJamRecomp  (-O3 and -flto)
    ninja -C build-pandory cattest                    # optional: the project's headless test tool

Changes (all behind `PANDORY_CABINET`, defined by `CMakeLists.txt`; the upstream Makefile builds are unchanged):
* `src/app/main.cpp`: the cabinet's keys as the defaults (1st player arrows + A B C, Start 1, coin I; 2nd player PageUp/PageDown/
  Home/End + K L M, Start 2, coin 9; the service key moves to 0), 1+2 together open the pause menu, A/K = OK and B/L = back in the
  menus, D = previous tab, OpenGL ES 2.0 context (the Mali-400 has no desktop GL), `NBA_PROFILE=1` timing line,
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
