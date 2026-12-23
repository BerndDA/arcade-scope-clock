/* From the bus' writes, each with its time, to samples for the DAC: slink.c, schip.c, and what keeps them in step.
 * No hardware here (test/player.c) */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "bus.h"
#include "schip.h"
#include "slink.h"

#define PLAYER_LEAD 128         /* samples calculated ahead, 4 ms: so late is a write heard */
#define PLAYER_STEP 32          /* calculated at once, 1 ms */
#define PLAYER_GONE 300000      /* us without a write: the clock is gone, or silent */

struct player {
	struct schip chip;
	struct slink_rx rx;
	bool (*take)(struct bus_write *w);
	void (*put)(uint32_t at, int16_t left, int16_t right);
	struct bus_write next;
	bool have;                  /* next is one */
	bool on;                    /* it is the SNES that is told, not a SID (its registers' writes don't count up) */
	int32_t good, bad;
	uint32_t made, heard, now;  /* samples so far; the last write's time */
	int32_t fade;               /* 0 to 256 */
	volatile bool stereo;       /* else both sides the same: only one may be connected */
	volatile int32_t volume;    /* 256: as the SNES */
	volatile uint32_t late;     /* times the DAC was faster */
	volatile int32_t peak;
};
void player_start(struct player *p, uint8_t *ram, bool (*take)(struct bus_write *), void (*put)(uint32_t, int16_t, int16_t), uint32_t played);
/* Again and again: the time, the sample being played. False: nothing to do yet. *event: what the clock wants besides */
bool player_run(struct player *p, uint32_t now, uint32_t played, enum slink_event *event);
