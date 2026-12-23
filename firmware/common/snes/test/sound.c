/* sdsp.c against LakeSnes' sound chip: the game's run (game.h), LakeSnes' own writes given to both, every voice's
 * envelope compared after each sample: `sound rom.sfc FRAMES` */
#include <stdio.h>
#include <stdlib.h>

#include "snes.h"
#include "smk.h"
#include "game.h"
#include "../sdsp.h"

void lake_dsp_write(Dsp *dsp, uint8_t adr, uint8_t val);
void lake_dsp_cycle(Dsp *dsp);

static struct sdsp ours;
static uint32_t t, wrong, compared, loud, ons;
static int32_t worst;
static bool begun;
static uint32_t ends, end_wrong, apart[8], longest, spells;    /* ENDX: ends seen; looks that differ, how long in a row */
static uint8_t struck, endx;

void dsp_write(Dsp *dsp, uint8_t adr, uint8_t val)
{
	if (begun) sdsp_write(&ours, t, adr, val);
	if (begun && adr == 0x4C) struck |= val;
	if (begun && adr == 0x7C) for (int i = 0; i < 8; i++) if (!ours.v[i].once) struck &= (uint8_t)~(1u << i);       /* (sdsp.c: a loop's end after that isn't exact) */
	if (adr == 0x4C) ons += (uint32_t)__builtin_popcount(val);
	lake_dsp_write(dsp, adr, val);
}
void dsp_cycle(Dsp *dsp)
{
	if (!begun) { sdsp_reset(&ours, dsp->apu->ram); begun = true; }
	lake_dsp_cycle(dsp);
	t++;
	if (t % 61 && t % 160) return;          /* (not each: it is to jump, too) */
	const uint8_t theirs = dsp->ram[0x7C], here = sdsp_endx(&ours, t);
	for (int i = 0; i < 8; i++) {
		if (!(struck >> i & 1)) continue;       /* (never struck: nothing to end) */
		ends += (theirs & ~endx) >> i & 1;
		if (!((theirs ^ here) >> i & 1)) { apart[i] = 0; continue; }
		end_wrong++;
		/* up to two looks: rounding. More: struck in the very sample in which the last block of the note before ended */
		if (++apart[i] == 3) spells++;
		if (apart[i] > longest) longest = apart[i];
	}
	endx = theirs;
	for (int i = 0; i < 8; i++) {
		const int32_t a = dsp->channel[i].gain, b = ours.v[i].gain;
		compared++;
		loud += a > 0;
		if (a == b) continue;
		if (abs(a - b) > worst) worst = abs(a - b);
		if (wrong++ < 12) printf("sample %u voice %d: %d (%d), ours %d (%d); srcn %d adsr %02x %02x gain %02x pitch %d once %d\n", t, i, a, dsp->channel[i].adsrState, b, ours.v[i].state,
			dsp->channel[i].srcn, dsp->ram[16 * i + 5], dsp->ram[16 * i + 6], dsp->ram[16 * i + 7], dsp->channel[i].pitch, ours.v[i].once);
	}
}

int main(int argc, char **argv)
{
	static uint8_t image[1 << 20];
	if (argc < 3) return 2;
	FILE *f = fopen(argv[1], "rb");
	const int len = (int)fread(image, 1, sizeof image, f), n = atoi(argv[2]);
	Snes *g = snes_init();
	smk_dsp_reset();
	snes_loadRom(g, image, len);
	for (int i = 1; i <= n; i++) {
		const uint16_t k = keys(i);
		snes_setButtonState(g, 1, 0, k >> 15 & 1);
		snes_setButtonState(g, 1, 4, k >> 11 & 1);
		snes_setButtonState(g, 1, 6, k >> 9 & 1);
		snes_runFrame(g);
	}
	printf("envelopes: %u compared (%u not silent) over %u samples and %u notes: %u wrong, by at most %d\n", compared, loud, t, ons, wrong, worst);
	printf("ENDX: %u samples came to their end, %u looks differ, %u times for more than two looks (at most %u)\n", ends, end_wrong, spells, longest);
	return wrong > 0 || spells * 500 > ends || !ends;
}
