/* A tracker's song (../../common/mod) out of this chip's RAM, instead of the SNES' sound: core 0 brings it here from the stick and says how it
 * is to sound, core 1 makes the samples. No hardware here (test/tracker.c) */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "told.h"

#define TRACKER_ROOM (240u * 1024)      /* the largest file */
#define TRACKER_RATE 32000u             /* the DAC's (dac.h) */

/* Core 0. A new song: stop, until silent is true (8 ms; core 1 has to run); then the file to the room, then begin */
void tracker_stop(void);
bool tracker_silent(void);
uint8_t *tracker_room(void);
bool tracker_begin(size_t size);                /* false: not a song */
void tracker_pause(bool on);                    /* (how loud: player.h) */
/* What there is to tell, TOLD_MOST bytes at most; 0: core 1 is still at it, or there is no song: again soon */
uint32_t tracker_tells(uint8_t *out);
/* Core 1: is there a song, or the end of one? Then its samples, left and right, 32 at most */
bool tracker_on(void);
void tracker_samples(int16_t *s, int n);
