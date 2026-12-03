/*
 * frank-redneck — the CD music (cd_music.c).
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef CD_MUSIC_H
#define CD_MUSIC_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* the game's (sounds.cpp) */
int frank_cd_play(int track);   /* 0: playing */
void frank_cd_stop(void);
void frank_cd_pause(int paused);
int frank_cd_active(void);
void frank_cd_volume(int volume);   /* 0..255 */

void frank_cd_service(void);                 /* core 0: the file read ahead */
void frank_cd_mix(int16_t *lr, int frames);  /* core 1: added to the mix, 44.1 kHz */

#ifdef __cplusplus
}
#endif

#endif
