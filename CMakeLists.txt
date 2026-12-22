# Build for the Pandory DX (ARM, SDL 2.0.7, OpenGL ES 2.0), added by the Pandory DX port. The upstream Makefile builds
# the Windows and desktop Linux versions; this file builds the same sources for the device.
cmake_minimum_required(VERSION 3.15)
project(nbajam_pandory C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(NBA_SDL2_INCLUDE "" CACHE PATH "Folder with SDL 2.0.7's SDL.h (headers only)")
set(NBA_SDL2_LIBRARY "" CACHE FILEPATH "The device's libSDL2-2.0.so.0")

# Profile-guided optimisation (see ports/pandory/pgo.sh): GEN builds the instrumented test tool, USE rebuilds the program with the profile
set(NBA_PGO "OFF" CACHE STRING "OFF, GEN or USE")
set(CORE_SRC
  src/emu/emu.cpp
  src/mame/cpu/tms34010/tms34010.cpp src/mame/cpu/tms34010/34010dsm.cpp
  src/mame/cpu/m6809/m6809.cpp src/mame/cpu/m6809/6x09dasm.cpp
  src/mame/cpu/adsp2100/adsp2100.cpp src/mame/cpu/adsp2100/2100dasm.cpp
  src/mame/sound/okiadpcm.cpp src/mame/ymfm/ymfm_opm.cpp src/mame/ymfm/ymfm_misc.cpp src/mame/ymfm/ymfm_adpcm.cpp src/mame/ymfm/ymfm_ssg.cpp
  src/board/midway_video.cpp src/board/williams_adpcm.cpp src/board/tunit.cpp src/board/dcs.cpp src/board/wunit.cpp)
set(APP_SRC
  src/app/main.cpp src/app/menu.cpp src/app/ui_draw.cpp src/app/cheats.cpp src/app/games.cpp src/app/romload.cpp
  src/app/netplay.cpp src/app/gl_present.cpp)

add_library(miniz STATIC src/third_party/miniz/miniz.c)
# the emulation core as a library only for the test tool; the program itself is built from all sources at once, for -flto
add_library(nbacore STATIC EXCLUDE_FROM_ALL ${CORE_SRC})
target_compile_options(nbacore PRIVATE -O3)
if(NBA_PGO STREQUAL "GEN")
  target_compile_options(nbacore PRIVATE -fprofile-generate -fprofile-update=atomic)
endif()
target_include_directories(nbacore PUBLIC src/emu src/mame src/board)
add_executable(NBAJamRecomp ${APP_SRC} ${CORE_SRC})
target_include_directories(NBAJamRecomp PRIVATE src/emu src/mame src/board src/app src/third_party/miniz src ${NBA_SDL2_INCLUDE})
target_compile_definitions(NBAJamRecomp PRIVATE PANDORY_CABINET=1)
target_link_libraries(NBAJamRecomp miniz ${NBA_SDL2_LIBRARY} m dl pthread)
# the interpreter is the hot loop: -O3 and link-time optimisation (read/write handlers get inlined into the CPU cores)
target_compile_options(NBAJamRecomp PRIVATE -O3 -flto=auto -fno-fat-lto-objects)
target_link_options(NBAJamRecomp PRIVATE -O3 -flto=auto -s)
if(NBA_PGO STREQUAL "USE")
  # the .gcda files of the profile run sit next to the objects (ports/pandory/pgo.sh puts them there)
  set_source_files_properties(${CORE_SRC} PROPERTIES COMPILE_OPTIONS "-fprofile-use;-fprofile-correction;-Wno-missing-profile;-Wno-coverage-mismatch")
endif()
set_target_properties(NBAJamRecomp PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin SKIP_BUILD_RPATH ON)

# Headless test tool (runs a game for N frames and writes a picture); not part of the device package.
add_executable(cattest tools/headless/cattest.cpp src/app/games.cpp src/app/romload.cpp src/app/cheats.cpp)
target_include_directories(cattest PRIVATE src/emu src/mame src/board src/app src/third_party/miniz src)
target_link_libraries(cattest nbacore miniz dl pthread)
if(NBA_PGO STREQUAL "GEN")
  target_link_options(cattest PRIVATE -fprofile-generate -fprofile-update=atomic)
  target_sources(cattest PRIVATE ports/pandory/pgo_shim.c)
endif()
set_target_properties(cattest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin EXCLUDE_FROM_ALL ON)
