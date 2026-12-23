/*
 * The SNES' sound chip without its sound: only how loud each of its eight voices is (its envelope, exactly), for a
 * game's sound played by something else. It costs little: from one change to the next, not sample by sample. Time is
 * the chip's own, in samples (32,000 a second). Not there: noise, pitch modulation's effect on a sample's length, echo.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

struct sdsp_voice {
	uint32_t t;               /* it is done up to here */
	uint8_t state, delay;     /* attack, decay, sustain, release; samples until it starts */
	uint8_t kon, once;        /* to be keyed on; the sample ends at `need`, without a loop */
	uint8_t ended;            /* 1: in its last block, where one without a loop falls silent; 2: past it (a loop: once); 3: and asked away */
	int32_t gain;             /* 0 to 2047 */
	uint32_t phase, need;     /* how far in the sample, 4096: one */
};
struct sdsp {
	struct sdsp_voice v[8];
	uint8_t reg[128];
	const uint8_t *aram;
};

void sdsp_reset(struct sdsp *d, const uint8_t *aram);
/* The register written at time t; first everything is brought up to there */
void sdsp_write(struct sdsp *d, uint32_t t, uint8_t adr, uint8_t val);
void sdsp_run(struct sdsp *d, uint32_t t);
/* What the chip can be asked for, up to t: ENDX, the samples that came to their end; ENVX of a voice */
uint8_t sdsp_endx(struct sdsp *d, uint32_t t);
uint8_t sdsp_envx(struct sdsp *d, uint32_t t, int voice);
static inline bool sdsp_mute(const struct sdsp *d) { return d->reg[0x6C] & 0x40; }
