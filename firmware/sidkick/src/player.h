/* From the bus' writes, each with its time, to samples for the DAC: slink.c, schip.c, and what keeps them in step.
 * No hardware here (test/player.c) */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "bus.h"
#include "schip.h"
#include "slink.h"

#define PLAYER_RATE 32000       /* samples a second, but for those by the bus */
#define PLAYER_LEAD 128         /* samples calculated ahead, 4 ms: so late is a write heard */
#define PLAYER_STEP 32          /* calculated at once, 1 ms */
#define PLAYER_GONE 300000      /* us without a write: the clock is gone, or silent */

#define PLAYER_FAR 512          /* ahead for a tracker's song: its rows and its picture take longer, and it has time */
/* Samples by the bus (SFILE_DAC): played so much later; so few left: none came, silence again for as long; the DAC's speed
 * follows the clock's by how many there are */
#define PLAYER_DAC_LEAD 440
#define PLAYER_DAC_SLOW 32000   /* fewer a second: some more in even steps between two. The lead stays short, and the DAC isn't made for so few */
#define PLAYER_DAC_LEAST 48
#define PLAYER_DAC_TRIM 4       /* steps of the DAC's divider at most, to each side */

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
	volatile int32_t volume;    /* of the SNES, 256: as it is */
	int32_t gain;               /* of all, on its way to the clock's volume (rx.volume), 32768: as it is */
	volatile uint32_t late;     /* times the DAC was faster */
	volatile int32_t peak;
	volatile uint32_t resets;   /* SLINK_RESET: the clock begins with the SNES */
	/* another source instead of the SNES, for as long as it says so (tracker.h); NULL: none. Set after player_start */
	bool (*other_on)(void);
	void (*other)(int16_t *s, int n);
	bool was_other, dac_dry;
	volatile bool still;        /* set: the SNES' chip reset, so that it writes no echo; its RAM stays as it is */
	/* the samples by the bus: so many a second, 0: none. rate: the DAC's (dac_rate); volatile as core 0 ends it, too */
	volatile uint32_t dac;
	void (*rate)(uint32_t hz, int faster);
	uint32_t dac_is, dac_looked, dac_times;
	int32_t dac_fill;           /* how many there are, smoothed, by 256 */
	int dac_trim;
	int16_t dac_last;
};
void player_start(struct player *p, uint8_t *ram, bool (*take)(struct bus_write *), void (*put)(uint32_t, int16_t, int16_t), uint32_t played);
/* Again and again: the time, the sample being played. False: nothing to do yet. *event: what the clock wants besides */
bool player_run(struct player *p, uint32_t now, uint32_t played, enum slink_event *event);
