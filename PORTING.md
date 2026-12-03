# frank-redneck: porting notes

Redneck Rampage on the RP2350, the way frank-duke3d, frank-blood and
frank-shadowwarrior are built: the game on JFBuild (BSzili's amiga branch with
the RP2350 work), jfaudiolib and jfmact, on frank-sdk.

## The game

Rednukem (NBlood's `source/rr`, GPL-2.0, upstream commit in
`third_party/rednukem/UPSTREAM.txt`) is on EDuke32's engine. As BSzili did for
NBlood (NBlood-Amiga) and PCExhumed (PCExhumed-Amiga), the game code is moved
onto JFBuild, kept C++:

- `third_party/rednukem/src`: Rednukem's game files (not the editor `m32*`,
  `astub`, not the Android/GTK/macOS/Windows front ends, not `mdump`); `n64/`
  (Duke 64, "reality") is not built: `REALITY` is 0, `frank_rr.cpp` has the
  few names the game still refers to
- `src/compat.h`, `compat.cpp`: NBlood-Amiga's EDuke32 compatibility layer
  (frank-blood's copy); `src/compat_rr.h`, `compat_rr.cpp`: what Rednukem
  needs besides (included at the end of compat.h)
- `src/stubs/`: EDuke32 headers with no JFBuild counterpart (GL renderers,
  ENet, Android...), empty or with the few types the game names; searched
  for `"..."` includes only (`-iquote`), so `<assert.h>` is the C library's
- `src/palette.h`, `palette.cpp`: NBlood-Amiga's, with a 16-entry base
  palette table
- `src/osdcmds_frank.cpp` replaces `osdcmds.cpp` (the console's commands:
  the board has no console window)
- JFBuild's `build.h`: `ENGINE_EDUKE32_V7` gives the sector, wall and sprite
  structures EDuke32's v7 unions (a sprite's `xyz`/`xy`/`vel`, a wall's `xy`)
  and padding names (`fogpal`, `blend`): the same bytes in the same order;
  `FRANK_REDNECK` adds EDuke32's multi-psky (each parallaxed picnum its own
  sky) and neartag's `tagsearch & 4`

All changes to the upstream code are marked `frank-redneck`.

## What had to change for the board

- the GRP is identified by its size, not a 141 MB CRC read
- the sounds are read when first played and stay purgeable (EDuke32 keeps
  all of them, locked); the movies (up to 5.3 MB) are read a 64 KB page at a
  time from the GRP (`ANIM_LoadAnimFile` in jfmact's animlib)
- the CON compiler starts with a 128 KB script buffer (4 MB in EDuke32)
- no per-actor timing (double maths and a clock read per actor per tic)
- `MAXSOUNDS` 1024, `MAXQUOTES` 2048, no network sync FIFO: 470 KB of PSRAM
  more for the engine cache (4.25 MB; about 400 KB stays free in play)
- no `std::atomic` in PSRAM: the RP2350's exclusive loads and stores do not
  work there (`fetch_add` spins for ever); `-fno-threadsafe-statics`
- `MAXYDIM` 320 on the board: the tilted view renders to a 320x320 tile
- `artLoadFiles`: JFBuild's loadpics writes the file number into
  `tiles000.art` itself
- a game error or an allocation that fails is an error screen with the
  console alive (`wm_msgbox`, `Xmalloc`), never a restart loop
- the CD music: `MUSIC/Track02.wav` .. `Track10.wav` (IMA ADPCM or PCM,
  22050 Hz stereo), frank-carma's player (`src/game/cd_music.c`), mixed at
  44.1 kHz with the effects

## Performance

- the renderer's spans can be drawn by core 1 (`FRANK_RSPLIT`, a-c.c): core 0
  puts each span in a ring, core 1 draws them between its video and sound
  work, core 0 takes solid spans back when the ring is full. The spans are
  PSRAM-bound (textures): +3-5 % only; the console's `rsplit 0` turns it off
- `engine.c` at -O3; the game's hottest functions in SRAM (`FRANK_HOT`: the
  sprite animation, the interpolation, VM_Execute, VM_Move, A_FindPlayer,
  S_Update, G_DrawRooms, G_MoveWorld): +4 %, out of the XIP cache the
  textures need
- benchmark: `frank.cfg` `vsync=0`, `ticks=4`, `args=-nologo`: the three
  attract demos, `demo demoN: F frames in T s = X fps` on the console. M2,
  504 MHz, HDMI: 52-55 fps; about 11 % of the time is the microSD (tiles the
  cache had to drop)

## The bench

- `tools/run.sh DIR SECONDS [T:"cmd"]...`: into BOOTSEL (the console's
  `~BOOT~`, else `tools/bootsel.sh`: an SWD reset and picotool's USB
  request), frank-sdk's boot guard count cleared over SWD, load, start, the
  console logged to `build/run.log`
- `tools/profile.py ELF N CORE` (PROBE=the Debug Probe): PC samples over SWD
- host build: `make -C third_party/rednukem`, run in `gamedata/rr` (the GRP
  and the CON files); `FRANK_HEADLESS=1 FRANK_DUMP=dir FRANK_KEYS=...`

## Data

`/redneck` on the card: REDNECK.GRP (from the CD's REDNECK.INS, an ARJ
archive), REDNECK.RTS, the .CON files, DEMO1-3.DMO, LOOKUP/PALETTE/TABLES.DAT,
and `MUSIC/Track02.wav` .. `Track10.wav` (the CD's audio tracks).
