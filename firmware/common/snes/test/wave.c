/* schip.c against LakeSnes' sound chip, each sample: `wave fuzz N`: N times random registers and memory;
 * `wave rom.sfc FRAMES [out.wav]`: the game's run (game.h): LakeSnes' writes given to ours, once each at its time, once
 * the sound RAM only at the end of each frame, as over a bus; then our own console with our chip (out.wav: that,
 * out-snes.wav: LakeSnes') */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "snes.h"
#include "smk.h"
#include "game.h"
#include "../console.h"
#include "../schip.h"

void lake_dsp_write(Dsp *dsp, uint8_t adr, uint8_t val);
void lake_dsp_cycle(Dsp *dsp);

/* The game's run: `one` has every byte at once, `late` the RAM's changes by the frame */
struct side { struct schip c; uint8_t ram[0x10000]; uint32_t wrong, first; int worst; } one, late;
static bool begun;
static uint32_t t, loud;
static int16_t *snes, *own;            /* both sounds */
static uint32_t own_n;
static uint8_t spcram[0x10000];        /* as only the sound processor wrote it */
static bool played[0x10000];           /* read by a voice */
static uint32_t rewritten, moved;      /* written after a voice had read it; bytes over the bus */

static void compare(struct side *s, const Dsp *d)
{
	int16_t o[2];
	schip_run(&s->c, o, 1);
	const int e = abs(o[0] - d->sampleOutL) + abs(o[1] - d->sampleOutR);
	if (!e) return;
	if (!s->wrong++) s->first = t;
	if (e > s->worst) s->worst = e;
}
void dsp_write(Dsp *dsp, uint8_t adr, uint8_t val)
{
	if (begun) { schip_write(&one.c, adr, val); schip_write(&late.c, adr, val); }
	lake_dsp_write(dsp, adr, val);
}
void dsp_cycle(Dsp *dsp)
{
	lake_dsp_cycle(dsp);
	if (!begun) return;
	compare(&one, dsp);
	compare(&late, dsp);
	for (int i = 0; i < 8; i++) if (dsp->channel[i].gain) for (int k = 0; k < 9; k++) played[(uint16_t)(dsp->channel[i].decodeOffset + k)] = true;
	loud += dsp->sampleOutL || dsp->sampleOutR;
	snes[2 * t] = dsp->sampleOutL; snes[2 * t + 1] = dsp->sampleOutR;
	t++;
}
static void spc_write(void *mem, uint16_t a, uint8_t v)
{
	apu_spcWrite(mem, a, v);
	one.ram[a] = v;
	if (played[a] && spcram[a] != v) rewritten++;
	spcram[a] = v;
}

/* Our console's writes to our chip */
static struct side mine;
static void run_to(uint32_t at) { if (at > own_n) { schip_run(&mine.c, own + 2 * own_n, (int)(at - own_n)); own_n = at; } }
static void written(struct console *c, uint32_t at, uint8_t adr, uint8_t val) { (void)c; run_to(at); schip_write(&mine.c, adr, val); }

static void changes(struct side *s, uint8_t *had, const uint8_t *is, uint32_t *n)
{
	for (int a = 0; a < 0x10000; a++) if (had[a] != is[a]) { s->ram[a] = had[a] = is[a]; if (n) ++*n; }
}

static void wav(const char *name, const int16_t *s, uint32_t n)
{
	FILE *f = fopen(name, "wb");
	const uint32_t h[11] = { 0x46464952, 36 + 4 * n, 0x45564157, 0x20746D66, 16, 0x00020001, 32000, 128000, 0x00100004, 0x61746164, 4 * n };
	if (!f) return;
	fwrite(h, 4, 11, f);
	fwrite(s, 4, n, f);
	fclose(f);
}

static int game(int argc, char **argv)
{
	static uint8_t image[1 << 20], had[0x10000];
	FILE *f = fopen(argv[1], "rb");
	if (!f) return 2;
	const int len = (int)fread(image, 1, sizeof image, f), n = atoi(argv[2]);
	fclose(f);
	const uint32_t room = ((uint32_t)n + 10) * 540;
	snes = calloc(room, 4); own = calloc(room, 4);
	Snes *g = snes_init();
	smk_dsp_reset();
	snes_loadRom(g, image, len);
	g->apu->spc->write = spc_write;
	schip_reset(&one.c, one.ram);
	schip_reset(&late.c, late.ram);
	begun = true;
	uint32_t most = 0, busy = 0;
	for (int i = 1; i <= n; i++) {
		const uint16_t k = keys(i);
		const uint32_t before = moved;
		snes_setButtonState(g, 1, 0, k >> 15 & 1);
		snes_setButtonState(g, 1, 4, k >> 11 & 1);
		snes_setButtonState(g, 1, 6, k >> 9 & 1);
		snes_runFrame(g);
		changes(&late, had, spcram, &moved);
		if (moved - before > most) most = moved - before;
		busy += moved - before > 512;
	}
	int bytes = 0;
	for (int a = 0; a < 0x10000; a++) bytes += played[a];
	printf("the game: %u samples (%u not silent): %u wrong, by at most %d\n", t, loud, one.wrong, one.worst);
	printf("the sound RAM a frame at a time: %u wrong (from %.1f s on), by at most %d; %u bytes moved, at most %u in a frame, over 512 in %u frames\n",
		late.wrong, late.first / 32000.0, late.worst, moved, most, busy);
	printf("the voices read %d bytes of it, %u changed after that\n", bytes, rewritten);
	const bool bad = one.wrong;

	/* our console */
	static uint8_t rom[0x80000 + 4], ram[0x20000 + 4], vram[0x10000 + 4], aram[0x10000 + 4], ipl[64];
	static struct console c;
	begun = false;
	memcpy(rom, image + (len & 0x3FF), 0x80000);
	snes_reset(g, true);
	for (int i = 0; i < 64; i++) ipl[i] = apu_read(g->apu, (uint16_t)(0xFFC0 + i));
	c.rom = rom; c.ram = ram; c.vram = vram; c.aram = aram;
	con_reset(&c, ipl);
	smk_dsp_reset();
	schip_reset(&mine.c, mine.ram);
	con_dsp = written;
	memset(had, 0, sizeof had);
	for (int i = 1; i <= n; i++) {
		con_frame(&c, keys(i));
		const uint32_t now = con_dsp_time(&c);
		if (now < room) run_to(now);
		changes(&mine, had, aram, NULL);
	}
	/* as loud, second by second? */
	int secs = 0, apart = 0;
	double worst = 0;
	for (uint32_t s = 0; (s + 1) * 32000 <= (t < own_n ? t : own_n); s++) {
		double a = 0, b = 0;
		for (uint32_t k = s * 64000; k < (s + 1) * 64000; k++) { a += snes[k] * (double)snes[k]; b += own[k] * (double)own[k]; }
		if (a < 1e6 && b < 1e6) continue;
		const double r = a > b ? a / (b + 1) : b / (a + 1);
		secs++; apart += r > 1.6;       /* 2 dB */
		if (r > worst) worst = r;
	}
	printf("our console with our chip: %u samples; %d seconds with sound, %d of them more than 2 dB louder or quieter\n", own_n, secs, apart);
	if (argc > 3) {
		char name[1024];
		wav(argv[3], own, own_n);
		snprintf(name, sizeof name, "%.*s-snes.wav", (int)strlen(argv[3]) - 4, argv[3]);
		wav(name, snes, t);
	}
	return bad;
}

static uint32_t seed = 1;
static uint32_t rnd(void) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }

/* Random notes; in blocks of random length unless the echo may write over the samples */
static int fuzz(int n)
{
	static Apu apu;
	static struct side s;
	static const uint8_t common[] = { 0x0C, 0x1C, 0x2C, 0x3C, 0x4C, 0x4C, 0x4C, 0x5C, 0x6C, 0x0D, 0x2D, 0x3D, 0x4D, 0x5D, 0x7D };
	uint32_t samples = 0, sound = 0, bad = 0;
	Dsp *d = dsp_init(&apu);
	for (int i = 0; i < n; i++) {
		const bool anywhere = i & 1;
		for (int a = 0; a < 0x10000; a++) apu.ram[a] = (uint8_t)rnd();
		for (int a = 0; a < 0x8000; a += 1 + rnd() % 40) if (rnd() & 1) apu.ram[a] &= 0xFE;    /* more that don't end */
		memcpy(s.ram, apu.ram, 0x10000);
		dsp_reset(d);
		schip_reset(&s.c, s.ram);
#define BOTH(a, v) do { const uint8_t a_ = (uint8_t)(a), v_ = (uint8_t)(v); lake_dsp_write(d, a_, v_); schip_write(&s.c, a_, v_); } while (0)
		for (int a = 0; a < 128; a++) BOTH(a, rnd());
		BOTH(0x5C, 0);
		for (int step = 0; step < 300; step++) {
			for (int k = rnd() % 6; k > 0; k--) {
				const uint8_t a = rnd() & 1 ? common[rnd() % sizeof common] : (uint8_t)(rnd() & 0x7F);
				uint8_t v = (uint8_t)rnd();
				if (a == 0x5C) v &= (uint8_t)(rnd() & rnd());
				if (a == 0x6C) v &= rnd() % 8 ? 0x3F : 0xFF;
				BOTH(a, v);
			}
			if (!anywhere) {        /* directory and samples below, echo above; its own bytes aside */
				BOTH(0x6D, 0x80 | (rnd() & 0x3F)); BOTH(0x7D, rnd() & 7);
				BOTH(0x6C, 0x20 | s.c.reg[0x6C]);
				if (rnd() & 1) BOTH(0x6C, s.c.reg[0x6C] & ~0x20);
			}
			const int len = 1 + rnd() % 100;
			int16_t o[200];
			if (anywhere) for (int k = 0; k < len; k++) schip_run(&s.c, o + 2 * k, 1);
			else {
				/* a sample running into the echo hears it up to a block later: only what doesn't is compared in blocks */
				bool into = false;
				for (int q = 0; q < 8; q++) into |= s.c.v[q].at >= 0x7C00;
				if (into) for (int k = 0; k < len; k++) schip_run(&s.c, o + 2 * k, 1);
				else {
					struct schip was = s.c;
					static uint8_t ram[0x10000];
					memcpy(ram, s.ram, sizeof ram);
					schip_run(&s.c, o, len);
					for (int q = 0; q < 8; q++) into |= s.c.v[q].at >= 0x7C00;
					if (into) {
						s.c = was;
						memcpy(s.ram, ram, sizeof ram);
						for (int k = 0; k < len; k++) schip_run(&s.c, o + 2 * k, 1);
					}
				}
			}
			for (int k = 0; k < len; k++) {
				lake_dsp_cycle(d);
				samples++;
				sound += d->sampleOutL || d->sampleOutR;
				if (o[2 * k] == d->sampleOutL && o[2 * k + 1] == d->sampleOutR) continue;
				if (bad++ < 5) printf("run %d step %d sample %d: %d %d, ours %d %d\n", i, step, k, d->sampleOutL, d->sampleOutR, o[2 * k], o[2 * k + 1]);
			}
		}
		if (memcmp(s.ram, apu.ram, 0x10000)) { if (bad++ < 5) printf("run %d: the RAM differs\n", i); }
	}
	printf("random: %u samples (%u not silent): %u wrong\n", samples, sound, bad);
	return bad > 0;
}

int main(int argc, char **argv)
{
	if (argc < 3) return 2;
	return !strcmp(argv[1], "fuzz") ? fuzz(atoi(argv[2])) : game(argc, argv);
}
