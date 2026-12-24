<a href="https://github.com/rh1tech/frank-build"><img src=".github/replaced-by-frank-build.svg" alt="This repository is archived. frank-redneck has been replaced by frank-build." width="100%"></a>

> [!IMPORTANT]
> **Redneck Rampage now lives in [frank-build](https://github.com/rh1tech/frank-build).** One firmware runs Duke Nukem 3D, NAM, Shadow Warrior, Blood and Redneck Rampage, and all new work happens there.
>
> **[Download frank-build](https://github.com/rh1tech/frank-build/releases/latest)**
>
> An SD card made for this firmware works in frank-build as it is. For the Waveshare RP2350-PiZero, frank-build has no ready image yet: the last release here still works on it, or build frank-build with `./build.sh Z0`.

# frank-redneck

Redneck Rampage, Xatrix Entertainment's 1997 shooter, for a single RP2350
with 8 MB of PSRAM, on every [frank-sdk](https://github.com/rh1tech/frank-sdk)
board with a picture: HDMI, VGA or composite video, the sound effects and
the CD music, and the game data on a microSD card. It runs on the FRANK M2:
52-55 fps in the benchmark demos (HDMI, vsync off), 44-45 fps in the attract
demos with vsync on. The other boards and outputs are built, not tried yet.

| Board | `FRANK_BOARD` | Video |
|---|---|---|
| Murmulator 2.0 / FRANK M2 | `M2` | HDMI, VGA (HSTX or PIO), composite |
| Murmulator 1.x + Pico 2 | `M1` | HDMI, VGA (PIO) |
| FRANK Next rev A, rev B (the master chip) | `NA`, `NB` | HDMI |
| FRANK Z0 | `FZ` | HDMI |
| FRANK Nano | `FN` | HDMI |
| Waveshare RP2350-PiZero | `Z0` | HDMI |
| Olimex PICO-PC + Pico 2 with PSRAM | `PC` | HDMI, VGA (HSTX or PIO) |
| UKTailwind Pico Computer 3 | `TW` | HDMI |
| Adafruit Fruit Jam | `AF` | HDMI |
| Olimex RP2350pc | `OL` | HDMI |

| | |
|---|---|
| ![The game, E1L1](screenshots/game1.png) | ![The game, E1L1](screenshots/game2.png) |
| ![The main menu](screenshots/menu.png) | ![The boot screen](screenshots/welcome.png) |

The game code is [Rednukem](https://github.com/nukeykt/NBlood) (NBlood's
`source/rr`), the EDuke32-based Redneck Rampage port, moved onto Jonathon
Fowler's [JFBuild](https://github.com/jonof/jfbuild) and its classic software
renderer the way BSzili moved NBlood and PCExhumed to the Amiga: a
compatibility layer under the game, the game itself kept as it is. The
engine, the sound library and the board code are
[frank-duke3d](https://github.com/rh1tech/frank-duke3d)'s.

- 320x200 8-bit software rendering, shown doubled on 640x480 at 60 Hz
- core 0 runs the game and the renderer; core 1 the video output, the sound
  mixer and the CD music, and it draws a share of the renderer's spans
- the CD music from the card (the game's audio tracks as WAV files), mixed
  with the effects
- sound on HDMI, the board's DAC (I2S), its codec's headphone jack or
  speaker, PWM or a DAC HAT, whichever the board has, switched in the
  settings while the game runs
- the intro movies, saving and loading, the attract-mode demos
- USB keyboard, mouse and gamepad on the board's USB host port
- Redneck Rampage (the full game, `REDNECK.GRP` of 141174222 bytes);
  single player. Rides Again's GRP is recognised but not tested.

## The microSD card

FAT32 or exFAT, with the game in `/redneck`:

```
/redneck/REDNECK.GRP        the game data
/redneck/REDNECK.RTS        the remote ridicule sounds
/redneck/*.CON              the game scripts (GAME.CON, DEFS.CON, USER.CON, ...)
/redneck/DEMO1.DMO ...      the attract-mode demos (optional)
/redneck/MUSIC/Track02.wav  the CD music (optional): tracks 2 to 10
  ...
/redneck/MUSIC/Track10.wav
/redneck/frank.cfg          optional, board options (src/main.c, src/settings.c)
```

From the CD, `REDNECK.INS` is an ARJ archive with the game's files (7-Zip
opens it); a GOG or a hard-disk install has them in its folder. The CD's
audio tracks 2-10 are the music: 22050 Hz stereo, IMA ADPCM (about 175 MB
for the nine) or 16-bit PCM, e.g. with ffmpeg:

```sh
ffmpeg -i "Track 02.wav" -ar 22050 -ac 2 -c:a adpcm_ima_wav -block_size 2048 Track02.wav
```

The game saves to `/redneck` (`saveNNNN.esv`) and keeps its settings in
`/redneck/rednukem.cfg`.

## Controls

The keyboard and mouse play as in the DOS game (the game's own Setup
menu changes the keys). A USB gamepad:

| Gamepad | |
|---|---|
| left stick | move, strafe |
| right stick | turn, look up and down |
| RB, RT | fire |
| A / B / X / Y | jump / crouch / open / kick |
| LB, LT | use the item |
| d-pad up, down | previous, next weapon |
| d-pad left, right | the items |
| left stick click | run |
| Back | the map |
| Start | the game's menu (Escape) |
| Select + Start | the settings |

## Settings (F12)

F12 (or a gamepad's Select+Start) opens the settings over the paused game,
drawn in the look of the game's own menus:

- **Sound**: the output (the board's DAC by default: the picture is plain
  DVI, which every monitor shows, until the sound goes to HDMI; Del held at
  power-on brings DVI back and the sound off HDMI; what the board has), it switches at once; the
  board's volume; stereo, swapped or mono; the effects and the CD music on
  or off and their volumes; Leonard's talk, the ambience
- **Mouse**: mouse look, inverted look, the game's sensitivity, the board's
  scale, the Y axis inverted
- **Gamepad**: on or off, the sticks' dead zone
- **Game**: auto aim, always run, the weapon switch, the crosshair, the
  messages, the level stats
- **Display**: brightness (as F11), the screen size, shadows, the screen
  tilt, vsync (60 fps, no tearing), an fps counter; on composite the TV
  system (PAL or NTSC)
- **Restart**

| | |
|---|---|
| ![Settings](screenshots/settings.png) | ![Settings: Display](screenshots/settings_display.png) |

On closing, what changed is saved: the game's settings to
`/redneck/rednukem.cfg`, the board's to `/redneck/frank.cfg`.

## Building

You need the Pico SDK 2.2, the Arm GNU toolchain, CMake and Ninja, and
frank-sdk (`git submodule update --init`).

```sh
./build.sh [BOARD] [options]      # a board of the table (M2 by default):
                                  # build/<board>[-<options>]/<board>_frank-redneck_<output>_<MHz>.uf2
./build.sh M2 -DFRANK_VIDEO_OUT=vga [-DFRANK_VGA_BACKEND=pio]   # VGA (M1: pio only)
./build.sh M2 -DFRANK_HDMI_BACKEND=murm   # plain DVI for older DVI monitors (no HDMI sound)
./build.sh M2 -DFRANK_VIDEO_OUT=composite                       # composite (M2, 504 MHz)
./build.sh M2 -DRR_OVERCLOCK=OFF    # 378 MHz instead of 504 (252 for PIO HDMI)
./build.sh Z0 -DFRANK_HDMI_BACKEND=murm -DRR_MHZ=378   # another clock: 252, 378 or 504
./build.sh M2 -DFRANK_CONSOLE=usb   # bench: the console on the USB port (build/m2-usb)
tools/flash.sh [build dir]  # "~BOOT~" on the console, then picotool (no button)
tools/run.sh [build dir] SECONDS ["T:command"...]   # flash, start, log the console
./release.sh                # every variant into release/
make -C third_party/rednukem # the Mac (SDL) build, run in the game's folder
```

The native USB port is the keyboard/mouse/gamepad host where it is the only
one (M1, M2, PC: no console; NA, NB, TW, OL: the console on the UART); on
Z0, FN, FZ and AF the console is the native port and the host PIO-USB.

`FRANK_SDK=<dir> ./build.sh` builds against another frank-sdk checkout.

Once per clone, `tools/install-hooks.sh` installs the git hooks
(`.githooks`).

PORTING.md covers what was changed for the board, the dual-core span
renderer, the benchmark and the bench tools.

## Credits

Redneck Rampage
- **Xatrix Entertainment** and **Interplay**: Redneck Rampage (1997)
- **Ken Silverman**: the [Build engine](http://advsys.net/ken/build.htm)

The game code
- **Nuke.YKT** and the NBlood contributors:
  [Rednukem](https://github.com/nukeykt/NBlood), the Redneck Rampage port
- **The EDuke32 team** ([voidpoint.io](https://voidpoint.io)): EDuke32, which
  Rednukem is built on
- **Jonathon Fowler**: [JFBuild](https://github.com/jonof/jfbuild),
  [JFAudioLib](https://github.com/jonof/jfaudiolib),
  [JFMACT](https://github.com/jonof/jfmact)
- **Szilárd "BSzili" Biró**: the Amiga ports of JFBuild and of NBlood and
  PCExhumed, the way the game was moved onto JFBuild here

Libraries and drivers
- **Raspberry Pi Ltd**: the [Pico SDK](https://github.com/raspberrypi/pico-sdk)
- [frank-sdk](https://github.com/rh1tech/frank-sdk): the board code (clocks,
  PSRAM, the console, recovery, HDMI/VGA/composite and HDMI's sound, I2S,
  the microSD, USB input); its own credits are in its README

RP2350 port
- **Mikhail Matveev** ([rh1.tech](https://rh1.tech), xtreme@rh1.tech): the
  port to RP2350, the dual-core span renderer, the boot screen, the CD music
  from the card. Sister ports:
  [frank-duke3d](https://github.com/rh1tech/frank-duke3d),
  [frank-blood](https://github.com/rh1tech/frank-blood),
  [frank-shadowwarrior](https://github.com/rh1tech/frank-shadowwarrior),
  [frank-diablo](https://github.com/rh1tech/frank-diablo),
  [frank-carma](https://github.com/rh1tech/frank-carma).

## License

frank-redneck is released under the GNU General Public License, version 2
(see `LICENSE`), as Rednukem is.

- The project's own code (`src/`, `tools/`, the build files) is
  Copyright (c) 2026 Mikhail Matveev ([rh1.tech](https://rh1.tech)),
  GPL-2.0-or-later.
- Rednukem is GPL-2.0 (`third_party/rednukem/gpl-2.0.txt`).
- The Build engine is covered by Ken Silverman's licence
  (`third_party/rednukem/jfbuild/buildlic.txt`), which allows non-commercial
  use only.
- frank-sdk is MIT (its third-party code keeps its own licences, listed in
  its LICENSE).
- The other parts keep the licences in their headers: GPL-2.0-or-later
  (JFAudioLib, JFMACT).

Redneck Rampage and its data belong to their owners. Nothing from the game is
included; you need your own copy.
