/*
 * Super Mario Kart's sound for a SID: what the SNES' sound chip plays, eight voices of samples, as register writes for
 * three voices, live. README.md, "The sound". Plain C, float only.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define SMK_TICKS 200   /* a second */

/* The sound chip at a tick: the samples keyed on since the last one, and what each voice does */
struct smk_sound {
	uint8_t keyed;                              /* a bit a voice */
	struct { uint8_t sample; uint16_t pitch, gain; uint8_t vol; } v[8];   /* pitch 4096: as recorded; gain to 2047; vol to 127 */
	uint32_t at;                                /* the sample of the chip's output it was taken at */
};

/* A write, us after the tick it belongs to began. The SID runs at 1 MHz */
typedef void (*smk_sid_emit)(void *ctx, uint32_t us, uint8_t reg, uint8_t val);

void smk_sid_reset(void);                       /* the SID was reset */
void smk_sid_tick(const struct smk_sound *s, smk_sid_emit emit, void *ctx);

/* The tap at LakeSnes' sound chip (sound1.c): the ticks since the last call, and where its output is now. A frame has 3 or 4 */
/* And its output itself, mono at 32 kHz: up to max samples from number `from` on (the last quarter second is kept); returns
   how many, *from the first one's number */
int smk_samples(int16_t *out, int max, uint32_t *from);
int smk_sound_take(struct smk_sound *out, int max, uint32_t *now);
