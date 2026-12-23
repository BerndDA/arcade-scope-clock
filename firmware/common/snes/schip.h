/*
 * The SNES' sound chip (S-DSP) with its sound: eight voices of BRR samples, envelopes, noise, pitch modulation, echo;
 * 32,000 stereo samples a second. For a processor of its own beside the console (the SIDKick pico, issue #19): it has
 * its own copy of the sound RAM, and nothing is read back from it (ENDX, ENVX, OUTX aren't there).
 * The same to the bit as LakeSnes' dsp.c (test/wave.c). Integers only.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

struct schip_voice {
	int16_t buf[12];        /* the last three groups of four decoded samples, the newest last */
	uint8_t turn;           /* groups decoded, modulo 3 */
	uint8_t block, delay;   /* where in the BRR block; samples until it starts */
	uint8_t state;          /* attack, decay, sustain, release */
	bool kon;
	uint16_t at;            /* the block */
	int32_t pos;            /* 0x1000: a sample */
	int32_t gain, pre;      /* 0 to 2047; before it was limited */
};
struct schip {
	struct schip_voice v[8];
	uint8_t reg[128];
	uint8_t *ram;           /* 64 KB; the echo writes there, too */
	uint16_t counter, noise;
	bool odd;
	uint16_t echo, echo_len;
	uint8_t fir;
	int16_t firl[16], firr[16];   /* each value twice, 8 apart */
};

void schip_reset(struct schip *c, uint8_t *ram);
/* A register, before the next sample */
void schip_write(struct schip *c, uint8_t adr, uint8_t val);
/* n samples, left and right in turn */
void schip_run(struct schip *c, int16_t *out, int n);
