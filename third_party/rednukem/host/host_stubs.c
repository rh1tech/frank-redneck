/* frank-redneck: the host build plays no CD music (the board's player
   streams MUSIC/TrackNN.wav from the card) */
int frank_cd_play(int track) { (void)track; return 1; }
void frank_cd_stop(void) { }
void frank_cd_pause(int paused) { (void)paused; }
int frank_cd_active(void) { return 0; }
void frank_cd_volume(int volume) { (void)volume; }

/* the startup window's hooks: none (the board's are in frlayer.c) */
struct startwin_settings;
int startwin_open(void) { return 0; }
int startwin_close(void) { return 0; }
int startwin_puts(const char *s) { (void)s; return 0; }
int startwin_settitle(const char *s) { (void)s; return 0; }
int startwin_idle(void *v) { (void)v; return 0; }
int startwin_run(struct startwin_settings *s) { (void)s; return 1; }

/* the heap in use at exit and at its peak (FRANK_MEMSTAT=1): what the board's
   PSRAM heap must hold */
#include <malloc/malloc.h>
#include <stdio.h>
#include <stdlib.h>
static void frank_memstat(void)
{
    malloc_statistics_t st;
    malloc_zone_statistics(NULL, &st);
    fprintf(stderr, "memstat: in use %zu KB, max %zu KB\n", st.size_in_use >> 10, st.max_size_in_use >> 10);
}
__attribute__((constructor)) static void frank_memstat_init(void)
{
    if (getenv("FRANK_MEMSTAT")) atexit(frank_memstat);
}
