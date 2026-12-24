/*
 * The clock's own sound driver: sound effects, the Westminster chimes, the
 * demo loop and BEAM RUNNER's theme as SID register writes, 50 ticks a
 * second. No C64 emulator and no tune data in RAM: each tick works out only
 * the writes of the current frame. Portable C, single-precision float, no
 * platform code; the writes go to a callback (the SID board's bus, or the
 * simulator's SID model).
 *
 * Music keeps running under the effects: an effect borrows its voices, and
 * the music's writes to them are skipped until the effect ends.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

/* The effects, in the order of enum scope_sfx (firmware/common/scope/game.h) */
enum sd_sfx {
	SD_SFX_START, SD_SFX_SHOT, SD_SFX_EXPLODE, SD_SFX_BIGBOOM, SD_SFX_SHIELD,
	SD_SFX_WAVE, SD_SFX_JUMP, SD_SFX_RING, SD_SFX_STOMP, SD_SFX_SPRING,
	SD_SFX_DIE, SD_SFX_CHECK, SD_SFX_CLEAR, SD_SFX_SQUISH,
	SD_SFX_TRAILER,   /* 44 s, all three voices and the filter: ends with sd_stop() if it is left early */
	SD_SFX_LIFE, SD_SFX_CRUMBLE, SD_SFX_BOSS,
	SD_SFX_COUNT
};

/* BEAM RUNNER's music: the theme, one for caves, one for the open air, the boss' */
enum sd_tune { SD_TUNE_THEME, SD_TUNE_CAVE, SD_TUNE_SEA, SD_TUNE_BOSS, SD_TUNE_COUNT };

/* Chimes: the quarters (Westminster, in E) and the full hour with its strokes */
enum sd_chime { SD_CHIME_Q1, SD_CHIME_Q2, SD_CHIME_Q3, SD_CHIME_HOUR };

typedef void (*sd_write_fn)(uint8_t reg, uint8_t val);

/* Where the writes go. Also forgets every track. */
void sd_init(sd_write_fn write);
void sd_clear(void);                   /* forget every track, no writes */

/* Start one; returns the voices it uses (bit 0 = voice 1) */
/* The fitted chip: an effect that uses the filter (squish) sets its cutoff
 * for that chip's curve, so it sounds alike on both. Default the 6581. */
void sd_chip(bool is8580);
int sd_sfx(int e);                     /* SD_SFX_*: -1 for an unknown one */
int sd_sfx_by_name(const char *name);  /* "shot", ...: the simulator's names; -1 if unknown */
const char *sd_sfx_name(int e);
int sd_chime(int kind, int hour);      /* hour 1..12 (0: 12) for SD_CHIME_HOUR */
int sd_demo(void);                     /* a short loop, for the Sound scene */
int sd_music(int tune);                /* SD_TUNE_*, loops; in place of the one that plays */
void sd_stop_music(void);              /* gates off, filter off, volume 15 */

void sd_stop(void);                    /* everything: no tracks, gates off, filter off, volume 15 */

/* Once per frame (20 ms): plays the writes due now */
void sd_tick(void);

int sd_tracks(void);                   /* tracks running */
int sd_voices(void);                   /* voices of all running tracks */
bool sd_music_on(void);
