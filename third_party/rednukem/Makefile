# frank-redneck: the Mac reference build of Rednukem on JFBuild (NB_SMALL,
# classic renderer, SDL), the same game and engine code as the firmware.
#
#   make -j8            ./rednukem, run from the game data directory
#
# Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
# SPDX-License-Identifier: GPL-2.0-or-later

RELEASE ?= 1
ENGINEROOT = jfbuild
MACTROOT = jfmact
AUDIOLIBROOT = jfaudiolib
SRC = src
OUT = build-host

ENGINEOPTS = PLATFORM=DARWIN NB_SMALL=1 NETCODE=0 WITHOUT_GTK=1 USE_POLYMOST=0 USE_OPENGL=0 USE_ASM=0 RELEASE=$(RELEASE)
DEFS = -DNB_SMALL=1 -DNETCODE_DISABLE -DFRANK_REDNECK -DENGINE_EDUKE32_V7 -DRENDERTYPESDL=1 \
	-DUSE_OPENGL=0 -DUSE_POLYMOST=0 -DNO_GCC_BUILTINS
ifneq ($(RELEASE),0)
OPT = -O2 -g
else
OPT = -Og -g
endif
SDLCFLAGS := $(shell sdl2-config --cflags)
SDLLIBS := $(shell sdl2-config --libs)
INCS = -iquote $(SRC)/stubs -I$(SRC) -I$(ENGINEROOT)/include -I$(MACTROOT) -I$(AUDIOLIBROOT)/include -I$(ENGINEROOT)/src
CXXFLAGS_GAME = $(OPT) -std=c++14 -w -fno-exceptions -fno-rtti -funsigned-char -fno-strict-aliasing \
	$(DEFS) -include compat.h $(INCS) $(SDLCFLAGS)
CFLAGS_MACT = $(OPT) -w -funsigned-char -fno-strict-aliasing $(DEFS) -I$(ENGINEROOT)/include -I$(MACTROOT) -I$(AUDIOLIBROOT)/include $(SDLCFLAGS)

GAMESRCS = $(filter-out $(SRC)/osdcmds.cpp,$(wildcard $(SRC)/*.cpp))
MACTSRCS = $(addprefix $(MACTROOT)/,util_lib.c file_lib.c control.c keyboard.c mouse.c mathutil.c scriplib.c animlib.c)
OBJS = $(patsubst $(SRC)/%.cpp,$(OUT)/game/%.o,$(GAMESRCS)) $(patsubst $(MACTROOT)/%.c,$(OUT)/mact/%.o,$(MACTSRCS)) \
	$(OUT)/host/host_stubs.o

ENGINELIB = $(ENGINEROOT)/libengine.a
AUDIOLIB = $(AUDIOLIBROOT)/libjfaudiolib.a
include $(AUDIOLIBROOT)/Makefile.shared

.PHONY: all clean $(ENGINELIB) $(AUDIOLIB)
all: rednukem

$(ENGINELIB):
	$(MAKE) -C $(ENGINEROOT) $(ENGINEOPTS) CPPFLAGS="-DENGINE_EDUKE32_V7 -DFRANK_REDNECK" libengine.a

$(AUDIOLIB):
	$(MAKE) -C $(AUDIOLIBROOT) $(ENGINEOPTS) libjfaudiolib.a

rednukem: $(OBJS) $(ENGINELIB) $(AUDIOLIB)
	$(CXX) -o $@ $(OBJS) $(ENGINELIB) $(AUDIOLIB) $(SDLLIBS) $(JFAUDIOLIB_LDFLAGS) -lm \
		-framework AppKit -framework AudioToolbox -framework AudioUnit -framework CoreAudio -framework CoreFoundation

$(OUT)/game/%.o: $(SRC)/%.cpp $(wildcard $(SRC)/*.h)
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS_GAME) -c $< -o $@

$(OUT)/host/%.o: host/%.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS_MACT) -c $< -o $@

$(OUT)/mact/%.o: $(MACTROOT)/%.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS_MACT) -c $< -o $@

clean:
	rm -rf $(OUT) rednukem
	$(MAKE) -C $(ENGINEROOT) $(ENGINEOPTS) clean
	$(MAKE) -C $(AUDIOLIBROOT) $(ENGINEOPTS) clean
