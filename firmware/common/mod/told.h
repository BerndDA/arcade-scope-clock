/*
 * A tracker's song that the SIDKick plays (../../sidkick/src/tracker.c): what it tells the clock about it every 20 ms, for MOD TUNES' picture.
 * The data of a SFILE_SONG packet (../snes/sfile.h). Both ends, without hardware.
 *   0 state   1 a sfile_result   2 channels   3 its core 1 busy, %   4-5 the row that plays   6-7 rows of its pattern   8-9 seconds played   10-11 the song's length in
 *   seconds   12-31 its title   32 times its sound was late, counting on, then only if it plays: 19 values for each channel's wave; 7 rows of the pattern: each
 *   channel's note, with up to 4 channels also the sample (that is all the picture shows)
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "scope.h"

enum told_state { TOLD_LOADS, TOLD_PLAYS, TOLD_WAITS, TOLD_ENDED, TOLD_NOT, TOLD_NO_SONG, TOLD_STATES };      /* WAITS: paused; NOT: result says why */
enum { TOLD_HEAD = 33, TOLD_MOST = TOLD_HEAD + SCOPE_MOD_CHANNELS * (SCOPE_MOD_WAVE + SCOPE_MOD_ROWS) };
#define TOLD_EVERY_US 20000
#define TOLD_FADE 6             /* seconds: so long it fades behind its length */

struct told {
	uint8_t state, result, busy, late;
	char title[21];
	struct scope_mod s;     /* channels, row, rows, seconds, length, wave, cell */
};
uint32_t told_pack(uint8_t out[TOLD_MOST], const struct told *t);
static inline void told_load(uint8_t *packed, uint8_t busy, uint8_t late) { packed[3] = busy; packed[32] = late; }      /* (who packs doesn't know these) */
bool told_read(struct told *t, const uint8_t *b, uint32_t n);   /* false: not such a one, t as it was. s.title is its title */
