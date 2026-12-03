# frank-redneck — the game as a static library: jfbuild (classic renderer,
# EDuke32's v7 structures), Rednukem (NBlood's source/rr, moved onto JFBuild
# by src/compat.h and compat_rr.h), jfmact and jfaudiolib, built for the
# RP2350. Its .bss goes to PSRAM (memmap_rr.ld matches librr.a).
#
# Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
# SPDX-License-Identifier: GPL-2.0-or-later

set(REPO_ROOT ${CMAKE_CURRENT_LIST_DIR})
set(RR ${REPO_ROOT}/third_party/rednukem)

set(RR_ENGINE_SRC a-c.c asmprot.c baselayer.c cache1d.c compat.c crc32.c
    defs.c engine.c kplib.c mmulti_null.c osd.c pragmas.c scriptfile.c
    textfont.c smalltextfont.c talltextfont.c)
list(TRANSFORM RR_ENGINE_SRC PREPEND ${RR}/jfbuild/src/)

# The game: every file of source/rr but the console commands (osdcmds.cpp,
# replaced by osdcmds_frank.cpp) and Duke 64's (n64/)
file(GLOB RR_GAME_SRC ${RR}/src/*.cpp)
list(REMOVE_ITEM RR_GAME_SRC ${RR}/src/osdcmds.cpp)

set(RR_MACT_SRC util_lib.c file_lib.c control.c keyboard.c mouse.c mathutil.c
    scriplib.c animlib.c)
list(TRANSFORM RR_MACT_SRC PREPEND ${RR}/jfmact/)

set(RR_AUDIO_SRC drivers.c fx_man.c cd.c multivoc.c mix.c mixst.c pitch.c
    music.c midi.c driver_nosound.c asssys.c)
list(TRANSFORM RR_AUDIO_SRC PREPEND ${RR}/jfaudiolib/src/)

add_library(rr STATIC
    ${RR_ENGINE_SRC} ${RR_GAME_SRC} ${RR_MACT_SRC} ${RR_AUDIO_SRC}
    ${REPO_ROOT}/src/game/frlayer.c
    ${REPO_ROOT}/src/game/driver_frank.c
    ${REPO_ROOT}/src/game/cd_music.c
    ${REPO_ROOT}/src/game/frmenu.cpp
    ${REPO_ROOT}/src/game/version.c)
target_include_directories(rr PUBLIC
    ${RR}/jfbuild/include ${RR}/jfmact ${RR}/jfaudiolib/include
    PRIVATE ${REPO_ROOT}/src/game/sysinc ${RR}/jfbuild/src ${RR}/jfaudiolib/src ${REPO_ROOT}/src ${REPO_ROOT}/src/game)
target_compile_definitions(rr PRIVATE
    NB_SMALL NETCODE_DISABLE NO_GCC_BUILTINS
    USE_POLYMOST=0 USE_OPENGL=0 USE_ASM=0 FRANK_BOARD=1 HAVE_FRANK=1
    FRANK_REDNECK ENGINE_EDUKE32_V7 FRANK_HLINE_CHECK
    FRANK_RSPLIT                 # core 1 draws the spans (a-c.c)
    FRANK_CACHE_BYTES=4456448    # the engine cache: tiles and sounds (4.25 MB)
    ${FRANK_DEFINITIONS})
# The game passes int32_t* where it wants int* (int32_t is long on
# arm-none-eabi, int on the hosts it was written on): same size, so make it int.
target_compile_options(rr PRIVATE -O2 -fno-strict-aliasing -funsigned-char
    -U__INT32_TYPE__ "-D__INT32_TYPE__=int" -U__UINT32_TYPE__ "-D__UINT32_TYPE__=unsigned int"
    -U__INT_LEAST32_TYPE__ "-D__INT_LEAST32_TYPE__=int" -U__UINT_LEAST32_TYPE__ "-D__UINT_LEAST32_TYPE__=unsigned int"
    -Wno-char-subscripts -Wno-unused -Wno-sign-compare -Wno-implicit-fallthrough
    -Wno-parentheses -Wno-missing-braces
    $<$<COMPILE_LANGUAGE:C>:-Wno-pointer-sign>)
# the game is C++ (EDuke32's): its compatibility header first, its stubs for
# the desktop's headers ("..." includes only), its own directory before the
# engine's (compat.h, palette.h)
set_source_files_properties(${RR_GAME_SRC} ${REPO_ROOT}/src/game/frmenu.cpp PROPERTIES COMPILE_OPTIONS
    "-std=gnu++14;-fno-exceptions;-fno-rtti;-fno-threadsafe-statics;-include;compat.h;-iquote;${RR}/src/stubs;-I${RR}/src;-w")
target_link_libraries(rr PUBLIC pico_stdlib)
# frank-sdk's headers (frlayer.c: frank/input.h, driver_frank.c: frank/audio.h):
# its libraries are INTERFACE ones, linked into the firmware only
foreach(_l frank_platform frank_audio frank_video frank_input frank_storage)
    target_include_directories(rr PRIVATE $<TARGET_PROPERTY:${_l},INTERFACE_INCLUDE_DIRECTORIES>)
    target_compile_definitions(rr PRIVATE $<TARGET_PROPERTY:${_l},INTERFACE_COMPILE_DEFINITIONS>)
endforeach()
# the renderer's span loops (a-c.c) unrolled: they are 40% of a frame
set_source_files_properties(${RR}/jfbuild/src/a-c.c PROPERTIES COMPILE_OPTIONS "-O3;-funroll-loops")
# the engine's scene work (scansector, drawsprite, the wall clipping) is core 0's frame now
set_source_files_properties(${RR}/jfbuild/src/engine.c PROPERTIES COMPILE_OPTIONS "-O3")
