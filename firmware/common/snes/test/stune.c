/* stune.c against LakeSnes' sound side: `stune SECONDS OUT_DIR|- file.spc ...`: each song there, here with our sound
 * chip beside it, and here with the chip at the end of the SID's bus (slink.h), as on the clock. OUT_DIR: also as WAVs,
 * NAME-snes.wav, NAME.wav (over the bus). Two voices with nearly the same note add up differently if one starts a sample
 * later: a song too far apart is judged by each of its voices alone */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "snes.h"
#include "../schip.h"
#include "../slink.h"
#include "../stune.h"

#define STEP 534u               /* samples: a frame's, */
#define STEP_US 16688u          /* and its time */

static struct stune tune;
static uint8_t file[STUNE_FILE + 0x8000], ram[0x10000 + 4], ram_far[0x10000];
static struct schip near, far;
static struct slink_tx tx;
static struct slink_rx rx;
static int16_t *snes, *a, *b;
static uint32_t n_ref, near_n, far_n, total, bus_us, begin_us, writes, reads[3];
static bool bus;
static int solo = -1;               /* this voice alone; -1: all */
static uint8_t only(uint8_t adr, uint8_t val) { return solo >= 0 && adr < 0x80 && (adr & 15) < 2 && adr >> 4 != solo ? 0 : val; }

/* LakeSnes */
void lake_dsp_write(Dsp *dsp, uint8_t adr, uint8_t val);
void lake_dsp_cycle(Dsp *dsp);
void dsp_write(Dsp *dsp, uint8_t adr, uint8_t val) { lake_dsp_write(dsp, adr, only(adr, val)); }
void dsp_cycle(Dsp *dsp)
{
	lake_dsp_cycle(dsp);
	if (n_ref < total) { snes[2 * n_ref] = dsp->sampleOutL; snes[2 * n_ref + 1] = dsp->sampleOutR; n_ref++; }
}
static uint8_t watched(void *mem, uint16_t adr)
{
	const Apu *const p = mem;
	if (adr == 0xF3) { const uint8_t r = p->dspAdr & 0x7F; reads[0] += r == 0x7C; reads[1] += (r & 15) == 8; reads[2] += (r & 15) == 9; }
	return apu_spcRead(mem, adr);
}
static void reference(size_t size)
{
	Apu *const p = apu_init(NULL);
	const uint8_t *const m = file + 0x100, *const r = file + 0x10100;
	apu_reset(p);
	p->spc->read = watched;
	p->spc->resetWanted = false;
	p->spc->pc = file[0x25] | file[0x26] << 8;
	p->spc->a = file[0x27]; p->spc->x = file[0x28]; p->spc->y = file[0x29]; p->spc->sp = file[0x2B];
	const uint8_t f = file[0x2A];
	p->spc->n = f >> 7; p->spc->v = f >> 6 & 1; p->spc->p = f >> 5 & 1; p->spc->b = f >> 4 & 1;
	p->spc->h = f >> 3 & 1; p->spc->i = f >> 2 & 1; p->spc->z = f >> 1 & 1; p->spc->c = f & 1;
	memcpy(p->ram, m, 0x10000);
	p->romReadable = m[0xF1] >> 7;
	if (p->romReadable && size >= STUNE_FILE) memcpy(p->ram + 0xFFC0, file + 0x101C0, 64);
	p->dspAdr = m[0xF2];
	memcpy(p->inPorts, m + 0xF4, 6);
	for (int i = 0; i < 3; i++) {
		p->timer[i].enabled = m[0xF1] >> i & 1;
		p->timer[i].target = m[0xFA + i];
		p->timer[i].counter = m[0xFD + i] & 15;
		p->timer[i].cycles = i == 2 ? 16 : 128;         /* (the file doesn't say when the next tick is: as we do) */
	}
	for (int i = 0; i < 8; i++) p->dsp->channel[i].adsrState = 3;      /* (released, or they sound without being struck) */
	for (int i = 0; i < 128; i++) if (i != 0x4C && i != 0x6C && i != 0x7C) lake_dsp_write(p->dsp, (uint8_t)i, only((uint8_t)i, r[i]));
	lake_dsp_write(p->dsp, 0x6C, r[0x6C]);
	lake_dsp_write(p->dsp, 0x4C, r[0x4C]);
	n_ref = 0;
	while (p->cycles < (uint64_t)total * 32 && !p->spc->stopped) spc_runOpcode(p->spc);
	apu_free(p);
}

static void near_to(uint32_t t) { if (t > total) t = total; if (t > near_n) { schip_run(&near, a + 2 * near_n, (int)(t - near_n)); near_n = t; } }
static void far_to(uint32_t t) { if (t > total) t = total; if (t > far_n) { schip_run(&far, b + 2 * far_n, (int)(t - far_n)); far_n = t; } }
static uint32_t us_of(uint32_t t) { return (uint32_t)((uint64_t)t * STEP_US / STEP); }
static void heard(uint32_t us, uint8_t adr, uint8_t val)
{
	bus_us = (int32_t)(us - bus_us) > 5 ? us : bus_us + 5;
	writes++;
	if (begin_us) far_to((uint32_t)((uint64_t)(bus_us - begin_us) * STEP / STEP_US));
	slink_heard(&rx, adr, val);
}
static void told(uint32_t t, uint8_t adr, uint8_t val)
{
	val = only(adr, val);
	if (bus) slink_dsp(&tx, begin_us + us_of(t), adr, val);
	else { near_to(t); schip_write(&near, adr, val); }
}

static void wav(const char *dir, const char *name, const char *end, const int16_t *s, uint32_t n)
{
	char path[1024];
	const uint32_t h[11] = { 0x46464952, 36 + 4 * n, 0x45564157, 0x20746D66, 16, 0x00020001, 32000, 128000, 0x00100004, 0x61746164, 4 * n };
	snprintf(path, sizeof path, "%s/%s%s.wav", dir, name, end);
	FILE *f = fopen(path, "wb");
	if (!f) return;
	fwrite(h, 4, 11, f); fwrite(s, 4, n, f); fclose(f);
}

/* Parts of 50 ms that are more than 2 dB louder or quieter, in a thousand; from: samples left out at the begin */
static int apart(const int16_t *p, const int16_t *q, uint32_t late, uint32_t from, int *loud)
{
	int n = 0, bad = 0;
	for (uint32_t s = from; s + 1600 + late <= total; s += 1600) {
		double x = 0, y = 0;
		for (uint32_t k = 2 * s; k < 2 * (s + 1600); k++) { x += p[k] * (double)p[k]; y += q[k + 2 * late] * (double)q[k + 2 * late]; }
		x = sqrt(x / 3200); y = sqrt(y / 3200);
		if (x < 40 && y < 40) continue;
		n++;
		bad += fabs(x - y) > 60 && (x > 1.26 * y || y > 1.26 * x);
	}
	*loud = n;
	return n ? bad * 1000 / n : 0;
}

/* One song, or one voice of it (solo) */
static bool song(const char *name, size_t size, const char *dir, int *worst)
{
	snes = calloc(total + 1, 4); a = calloc(total + 1, 4); b = calloc(total + 1, 4);
	memset(reads, 0, sizeof reads);
	reference(size);

	/* the chip beside it, in the same memory */
	stune_load(&tune, file, size, ram);
	bus = false;
	near_n = 0;
	tune.out = told;
	schip_reset(&near, ram);
	for (int v = 0; v < 8; v++) near.v[v].state = 3;
	stune_registers(&tune);
	for (uint32_t t = 0; t < total; t += 32) { stune_run(&tune, t + 32); near_to(t + 32); }

	/* over the bus: all the RAM first, as much of it as the bus takes */
	bus = true;
	far_n = bus_us = begin_us = writes = 0;
	stune_load(&tune, file, size, ram);
	tune.out = told;
	memset(ram_far, 0, sizeof ram_far);
	schip_reset(&far, ram_far);
	slink_listen(&rx, &far);
	memset(spc_dirty, 0, sizeof spc_dirty);
	slink_start(&tx, ram, heard, 0);
	slink_all(&tx, 0, NULL, 0);
	uint32_t us = 0;
	for (bool left = true; left;) {         /* the song waits */
		slink_frame(&tx, us, STEP_US, spc_dirty);
		us += STEP_US;
		slink_until(&tx, us - 1);
		left = tx.busy;
		for (int k = 0; k < 64; k++) left |= tx.todo[k] != 0;
		if (us > 20000000) { printf("%s: the RAM never arrives\n", name); return false; }
	}
	const uint32_t ram_us = us;
	begin_us = us + 1000;
	far_n = writes = 0;
	stune_registers(&tune);
	for (uint32_t t = 0, at = begin_us; t < total; t += STEP, at += STEP_US) {
		slink_frame(&tx, at, STEP_US, spc_dirty);
		stune_run(&tune, t + STEP);
		slink_until(&tx, at + STEP_US - 1);
	}
	far_to(total);

	int loud, loud2;
	const int x = apart(snes, a, 0, 1600, &loud), y = apart(snes, b, 0, 1600, &loud2);
	bool bad = x > 20 || y > 40 || !loud;
	*worst = x > y ? x : y;
	if (solo >= 0) { free(snes); free(a); free(b); return x <= 20 && y <= 40; }     /* (it may be silent) */
	int alone = 0;
	if (bad && loud) {
		int16_t *const was[3] = { snes, a, b };
		const uint32_t had = writes;
		bad = false;
		for (solo = 0; solo < 8; solo++) { int w; bad |= !song(name, size, dir, &w); if (w > alone) alone = w; }
		solo = -1;
		snes = was[0]; a = was[1]; b = was[2];
		writes = had;
	}
	char voices[64] = "";
	if (alone || x > 20 || y > 40) snprintf(voices, sizeof voices, " (a voice alone at most %d)", alone);
	printf("%-10s \"%s\" %u s: beside it %d of 1000 parts apart, over the bus %d (of %d)%s; asks ENDX %u, ENVX %u, OUTX %u times; the RAM %.1f s, then %u writes a second%s\n",
		name, tune.title, (unsigned)tune.seconds, x, y, loud, voices, (unsigned)reads[0], (unsigned)reads[1], (unsigned)reads[2], ram_us / 1e6, (unsigned)((uint64_t)writes * 32000 / total), bad ? "  WRONG" : "");
	if (strcmp(dir, "-")) { wav(dir, name, "-snes", snes, total); wav(dir, name, "", b, total); }
	free(snes); free(a); free(b);
	return !bad;
}

int main(int argc, char **argv)
{
	int fail = 0;
	if (argc < 4) return 2;
	total = (uint32_t)atoi(argv[1]) * 32000;
	for (int i = 3; i < argc; i++) {
		FILE *f = fopen(argv[i], "rb");
		const size_t size = f ? fread(file, 1, sizeof file, f) : 0;
		if (f) fclose(f);
		const char *const slash = strrchr(argv[i], '/');
		char name[256];
		snprintf(name, sizeof name, "%.*s", (int)strcspn(slash ? slash + 1 : argv[i], "."), slash ? slash + 1 : argv[i]);
		if (!stune_load(&tune, file, size, ram)) { printf("%s: no .spc file\n", name); fail = 1; continue; }
		const bool ok = song(name, size, argv[2], &(int){0});
		fail |= !ok;
	}
	return fail;
}
