/* A tap at the sound chip: LakeSnes' dsp.c, unchanged, is compiled with its dsp_write and dsp_cycle renamed (build.js),
 * and these take their place: 200 times a second they note what the voices do */
#include <stdlib.h>

#include "dsp.h"
#include "smksid.h"

#define EVERY 160   /* samples at 32 kHz */
#define KEEP  64

void lake_dsp_write(Dsp *dsp, uint8_t adr, uint8_t val);
void lake_dsp_cycle(Dsp *dsp);

static struct smk_sound ring[KEEP];
static unsigned head, tail;   /* free-running */
static uint32_t samples;
static uint8_t keyed;
static int16_t mono[0x2000];

void dsp_write(Dsp *dsp, uint8_t adr, uint8_t val)
{
	if (adr == 0x4C) keyed |= val;
	lake_dsp_write(dsp, adr, val);
}

void dsp_cycle(Dsp *dsp)
{
	lake_dsp_cycle(dsp);
	mono[samples % 0x2000] = (int16_t)((dsp->sampleOutL + dsp->sampleOutR) / 2);
	if (++samples % EVERY) return;
	struct smk_sound *s = &ring[head++ % KEEP];
	if (head - tail > KEEP) tail = head - KEEP;   /* nobody listens */
	s->keyed = keyed;
	keyed = 0;
	s->at = samples;
	for (int i = 0; i < 8; i++) {
		const DspChannel *c = &dsp->channel[i];
		s->v[i].sample = c->srcn;
		s->v[i].pitch = c->pitch;
		s->v[i].gain = dsp->mute ? 0 : c->gain;
		s->v[i].vol = (uint8_t)((abs(c->volumeL) + abs(c->volumeR)) / 2);
	}
}

int smk_samples(int16_t *out, int max, uint32_t *from)
{
	int n = 0;
	if (samples - *from > 0x2000) *from = samples > 0x2000 ? samples - 0x2000 : 0;
	for (uint32_t i = *from; i != samples && n < max; i++) out[n++] = mono[i % 0x2000];
	return n;
}

int smk_sound_take(struct smk_sound *out, int max, uint32_t *now)
{
	int n = 0;
	while (tail != head && n < max) out[n++] = ring[tail++ % KEEP];
	*now = samples;
	return n;
}
