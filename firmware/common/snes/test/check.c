/* Our two processors against LakeSnes', instruction by instruction: `check fuzz N` each instruction N times with
 * random registers and memory; `check rom.sfc FRAMES` over the game (registers, writes, cycles) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "snes.h"
#include "smk.h"
#include "../spc.h"
#include "../w65.h"

void lake_cpu_runOpcode(Cpu *);
void lake_spc_runOpcode(Spc *);

struct acc { uint32_t a; uint8_t v, w; };
static struct acc lg[64];
static int nlg, rep, bad, errors;
static struct w65 T;
static struct spc U;
static uint8_t ram2[0x20000 + 4], aram2[0x10000 + 4], rom[0x80000 + 4], image[1 << 20];

static uint32_t replay(uint32_t a, int w, uint32_t v)
{
	/* (in any order: theirs writes a word it has changed from its high byte down) */
	for (int i = 0; i < nlg; i++)
		if (lg[i].a == a && lg[i].w == w) { lg[i].w |= 2; if (w && lg[i].v != v) bad |= 1; return lg[i].v; }
	bad |= 2;
	return 0;
}
uint32_t w65_in(struct w65 *s, uint32_t a) { (void)s; return replay(a, 0, 0); }
void w65_out(struct w65 *s, uint32_t a, uint32_t v) { (void)s; replay(a, 1, v); }
uint32_t spc_in(struct spc *s, uint32_t a) { (void)s; return replay(a, 0, 0); }
void spc_out(struct spc *s, uint32_t a, uint32_t v) { (void)s; replay(a, 1, v); }

static int ramof(uint32_t a)   /* the console's memory at a, -1: none */
{
	const uint32_t b = a >> 16;
	if (b == 0x7E || b == 0x7F) return (int)(a & 0x1FFFF);
	return (b & 0x7F) < 0x40 && (a & 0xFFFF) < 0x2000 ? (int)(a & 0x1FFF) : -1;
}
static void pages(void)
{
	T.ram = ram2;
	for (uint32_t p = 0; p < W65_PAGES; p++) {
		const uint32_t q = p & 2047, a = q << 13, b = a >> 16, lo = a & 0xFFFF;
		uint8_t *m = 0;
		int w = 0;
		if (ramof(a) >= 0) { m = ram2 + ramof(a); w = 1; }
		else if ((b & 0x7F) >= 0x40 || lo >= 0x8000) m = rom + (a & 0x7FFFF);
		T.rd[p] = m ? (uintptr_t)m - (p << 13) : 0;
		T.wr[p] = w ? (uintptr_t)m - (p << 13) : 0;
	}
}
static uint32_t cflags(const Cpu *c) { return (uint32_t)(c->n << 7 | c->v << 6 | c->mf << 5 | c->xf << 4 | c->d << 3 | c->i << 2 | c->z << 1 | c->c); }
static uint32_t sflags(const Spc *c) { return (uint32_t)(c->n << 7 | c->v << 6 | c->p << 5 | c->b << 4 | c->h << 3 | c->i << 2 | c->z << 1 | c->c); }
static void from_cpu(const Cpu *c)
{
	T.a = c->a; T.x = c->x; T.y = c->y; T.s = c->sp; T.d = c->dp; T.pc = c->pc; T.db = (uint32_t)c->db << 16; T.k = (uint32_t)c->k << 16;
	T.p = cflags(c); T.e = c->e; T.irq = T.nmi = T.waiting = 0; T.cyc = 1;
}
static uint64_t steps[2], cost[2], ours[2];
static uint8_t seen[1024], sseen[256];

static void compare_cpu(const Cpu *c, int op, uint32_t from)
{
	if (T.a != c->a || T.x != c->x || T.y != c->y || T.s != c->sp || T.d != c->dp || T.pc != c->pc || T.db != (uint32_t)c->db << 16 ||
	    T.k != (uint32_t)c->k << 16 || T.p != cflags(c) || T.e != c->e) bad |= 4;
	for (int i = 0; i < nlg; i++) if (lg[i].w & 1 && ramof(lg[i].a) >= 0) {
		int last = 1;
		for (int j = i + 1; j < nlg; j++) if (lg[j].w & 1 && ramof(lg[j].a) == ramof(lg[i].a)) last = 0;
		if (last && ram2[ramof(lg[i].a)] != lg[i].v) { bad |= 8; ram2[ramof(lg[i].a)] = lg[i].v; }
	}
	if (!bad) return;
	if (errors++ < 20) {
		if (errors < 30) printf("65816 %02x at %06x: wrong %d\n  ours   a %04x x %04x y %04x s %04x d %04x pc %06x db %02x p %02x\n  theirs a %04x x %04x y %04x s %04x d %04x pc %06x db %02x p %02x\n", op, from, bad,
			T.a, T.x, T.y, T.s, T.d, T.k | T.pc, T.db >> 16, T.p, c->a, c->x, c->y, c->sp, c->dp, c->k << 16 | c->pc, c->db, cflags(c));
		for (int i = 0; i < nlg; i++) printf("  %c %06x %02x", lg[i].w & 1 ? 'w' : 'r', lg[i].a, lg[i].v);
		puts("");
	}
	bad = 0;
}
static void compare_spc(const Spc *c, int op, uint32_t from)
{
	if (U.a != c->a || U.x != c->x || U.y != c->y || U.sp != c->sp || U.pc != c->pc || U.p != sflags(c)) bad |= 4;
	for (int i = 0; i < nlg; i++) if (lg[i].w & 1 && (lg[i].a < 0xF0 || lg[i].a > 0xFF)) {
		int last = 1;
		for (int j = i + 1; j < nlg; j++) if (lg[j].w & 1 && lg[j].a == lg[i].a) last = 0;
		const uint8_t m = U.rom && lg[i].a >= 0xFFC0 ? U.under[lg[i].a - 0xFFC0] : aram2[lg[i].a];
		if (last && m != lg[i].v) bad |= 8;
	}
	if (!bad) return;
	if (errors++ < 20) {
		printf("SPC700 %02x at %04x: wrong %d\n  ours   a %02x x %02x y %02x s %02x pc %04x p %02x\n  theirs a %02x x %02x y %02x s %02x pc %04x p %02x\n", op, from, bad,
			U.a, U.x, U.y, U.sp, U.pc, U.p, c->a, c->x, c->y, c->sp, c->pc, sflags(c));
		for (int i = 0; i < nlg; i++) printf("  %c %04x %02x", lg[i].w & 1 ? 'w' : 'r', lg[i].a, lg[i].v);
		puts("");
	}
	bad = 0;
}

/* Random */
static uint32_t seed = 1;
static uint32_t rnd(void) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }
static uint8_t ram1[0x20000], aram1[0x10000];
static void note(uint32_t a, uint8_t v, int w) { if (nlg < 64) lg[nlg++] = (struct acc){ a, v, (uint8_t)w }; }
static uint8_t frd(void *m, uint32_t a)
{
	(void)m;
	const uint32_t b = a >> 16 & 0x7F;
	const uint8_t v = ramof(a) >= 0 ? ram1[ramof(a)] : b >= 0x40 || (a & 0xFFFF) >= 0x8000 ? rom[a & 0x7FFFF] : (uint8_t)rnd();
	note(a, v, 0);
	return v;
}
static void fwr(void *m, uint32_t a, uint8_t v) { (void)m; if (ramof(a) >= 0) ram1[ramof(a)] = v; note(a, v, 1); }
static void fid(void *m, bool w) { (void)m; (void)w; }
static uint8_t srd(void *m, uint16_t a) { (void)m; const uint8_t v = a >= 0xF0 && a < 0x100 ? (uint8_t)rnd() : aram1[a]; note(a, v, 0); return v; }
static void swr(void *m, uint16_t a, uint8_t v) { (void)m; aram1[a] = v; note(a, v, 1); }

static int fuzz(int n)
{
	for (uint32_t i = 0; i < sizeof rom; i++) rom[i] = (uint8_t)rnd();
	for (int i = 0; i < 0x20000; i++) ram1[i] = ram2[i] = (uint8_t)rnd();
	for (int i = 0; i < 0x10000; i++) aram1[i] = aram2[i] = (uint8_t)rnd();
	pages();
	Cpu *c = cpu_init(0, frd, fwr, fid);
	cpu_reset(c, true);
	c->resetWanted = false;
	for (int op = 0; op < 256; op++) for (int m = 0; m < 4; m++) for (int k = 0; k < n; k++) {
		if (op == 0xCB || op == 0xDB) continue;   /* waiting: not one step */
		const uint32_t pc = 0x8010 + rnd() % 0x7F00;
		c->k = 0x80 | (rnd() & 0x3F); c->pc = (uint16_t)pc;
		rom[(((uint32_t)c->k << 16) | pc) & 0x7FFFF] = (uint8_t)op;
		c->a = (uint16_t)rnd(); c->x = (uint16_t)rnd(); c->y = (uint16_t)rnd();
		if (rnd() & 1) c->x &= 0x1FFF;
		c->sp = (uint16_t)(0x100 + rnd() % 0x1D00); c->dp = (uint16_t)(rnd() & 1 ? rnd() % 0x1C00 : rnd()); c->db = (uint8_t)rnd();
		if (rnd() & 1) c->db = 0x7E;
		c->n = rnd() & 1; c->v = rnd() & 1; c->d = !(rnd() & 3); c->i = 1; c->z = rnd() & 1; c->c = rnd() & 1; c->e = false;
		c->mf = m >> 1; c->xf = m & 1; if (c->xf) { c->x &= 0xFF; c->y &= 0xFF; }
		from_cpu(c);
		nlg = rep = bad = 0;
		cpu_runOpcode(c);
		/* a word across the end of a page into other memory, or round the 64 KB: we don't keep to it */
		int edge = 0;
		for (int i = 0; i + 1 < nlg; i++) for (int j = i + 1; j < nlg; j++) {
			const uint32_t a = lg[i].a, b = lg[j].a;
			if ((a & 0x1FFF) == 0x1FFF && (b & 0x1FFF) == 0) edge = 1;
			if ((b & 0x1FFF) == 0x1FFF && (a & 0x1FFF) == 0) edge = 1;
		}
		/* a decimal sum of digits that are none, too */
		if (c->d && ((op & 0x1F) == 1 || (op & 3) == 3 || (op & 3) == 1 || (op & 0x1F) == 0x12) && (op >> 5 == 3 || op >> 5 == 7)) {
			uint32_t t = T.a;
			for (int i = 0; i < 4; i++, t >>= 4) if ((t & 15) > 9) edge = 1;
			const int w = m >> 1 ? 1 : 2;
			for (int i = nlg - w; i < nlg; i++) if (i >= 0 && ((lg[i].v & 15) > 9 || lg[i].v > 0x99)) edge = 1;
		}
		if (edge) { for (int i = 0; i < nlg; i++) if (lg[i].w & 1 && ramof(lg[i].a) >= 0) ram2[ramof(lg[i].a)] = lg[i].v; continue; }
		w65_run(&T);
		compare_cpu(c, op, (uint32_t)c->k << 16 | pc);
		steps[0]++;
	}
	const int extra = memcmp(ram1, ram2, sizeof ram1) != 0;
	Spc *z = spc_init(0, srd, swr, fid);
	spc_reset(z, true);
	z->resetWanted = false;
	U.ram = aram2;
	for (int op = 0; op < 256; op++) for (int k = 0; k < n * 2; k++) {
		if (op == 0xEF || op == 0xFF) continue;
		const uint32_t pc = 0x400 + rnd() % 0xF000;
		aram1[pc] = aram2[pc] = (uint8_t)op;
		z->pc = (uint16_t)pc; z->a = (uint8_t)rnd(); z->x = (uint8_t)rnd(); z->y = (uint8_t)rnd(); z->sp = (uint8_t)rnd();
		if (op == 0x9E && !z->x) z->x = 1;
		const uint32_t f = rnd();
		z->n = f >> 7 & 1; z->v = f >> 6 & 1; z->p = f >> 5 & 1; z->b = f >> 4 & 1; z->h = f >> 3 & 1; z->i = f >> 2 & 1; z->z = f >> 1 & 1; z->c = f & 1;
		U.a = z->a; U.x = z->x; U.y = z->y; U.sp = z->sp; U.pc = z->pc; U.p = sflags(z); U.cyc = 1;
		nlg = rep = bad = 0;
		do spc_runOpcode(z); while (z->step);
		int near = 0;   /* writes into the instruction itself, vectors and pointers in the registers */
		for (int i = 0; i < nlg; i++) if (lg[i].w & 1 && lg[i].a >= pc && lg[i].a < pc + 4) near = 1;
		if (near || (op == 0x1F && (lg[4].a - 0xEF < 17))) { memcpy(aram2, aram1, sizeof aram1); continue; }
		spc_run(&U);
		compare_spc(z, op, pc);
		steps[1]++;
	}
	int extra2 = 0;
	for (int i = 0; i < 0x10000; i++) if ((i < 0xF0 || i > 0xFF) && aram1[i] != aram2[i]) extra2 = 1;
	printf("random: %llu 65816 and %llu SPC700 instructions, %d wrong%s\n", (unsigned long long)steps[0], (unsigned long long)steps[1], errors, extra || extra2 ? ", other memory changed" : "");
	return errors || extra || extra2;
}

/* The game */
static Snes *g;
static int follow;
static CpuReadHandler R0; static CpuWriteHandler W0; static CpuIdleHandler I0; static SpcReadHandler SR; static SpcWriteHandler SW;
static uint64_t now;
static uint8_t grd(void *m, uint32_t a) { const uint8_t v = R0(m, a); note(a, v, 0); return v; }
static void gwr(void *m, uint32_t a, uint8_t v) { note(a, v, 1); W0(m, a, v); }
static uint8_t gsr(void *m, uint16_t a) { const uint8_t v = SR(m, a); note(0x1000000 | a, v, 0); return v; }
static void gsw(void *m, uint16_t a, uint8_t v) { note(0x1000000 | a, v, 1); SW(m, a, v); }
/* (the sound processor runs inside the other's accesses: its own log) */
static struct acc other[64]; static int nother;
void spc_runOpcode(Spc *c)
{
	if (!follow || c->resetWanted || c->stopped) { lake_spc_runOpcode(c); if (follow) { memcpy(aram2, g->apu->ram, 0x10000); } return; }
	static uint32_t pc; static int op; static struct acc mine[64]; static int nmine; static uint64_t from;
	struct acc keep[64]; const int nkeep = nlg, rkeep = rep, bkeep = bad;
	memcpy(keep, lg, sizeof lg);
	if (!c->step) {
		pc = c->pc; nmine = 0; from = g->apu->cycles;
		U.a = c->a; U.x = c->x; U.y = c->y; U.sp = c->sp; U.pc = c->pc; U.p = sflags(c); U.cyc = 1;
		U.rom = g->apu->romReadable;
	}
	memcpy(lg, mine, sizeof lg); nlg = nmine; rep = bad = 0;
	lake_spc_runOpcode(c);
	if (c->step == 1 && nlg) op = lg[0].v;
	memcpy(mine, lg, sizeof lg); nmine = nlg;
	if (!c->step) {
		for (int i = 0; i < nlg; i++) lg[i].a &= 0xFFFF;
		if (U.rom) for (int i = 0; i < 64; i++) aram2[0xFFC0 + i] = apu_read(g->apu, (uint16_t)(0xFFC0 + i));
		spc_run(&U);
		for (int i = 0; i < nlg; i++) if (lg[i].w & 1 && lg[i].a - 0xF0 < 16) aram2[lg[i].a] = lg[i].v;
		compare_spc(c, op, pc);
		if (U.rom && !g->apu->romReadable) memcpy(aram2 + 0xFFC0, g->apu->ram + 0xFFC0, 64);
		sseen[op] = 1; steps[1]++; cost[1] += g->apu->cycles - from; ours[1] += (uint64_t)(1 - U.cyc);
	}
	memcpy(lg, keep, sizeof lg); nlg = nkeep; rep = rkeep; bad = bkeep;
	(void)other; (void)nother;
}
void cpu_runOpcode(Cpu *c)
{
	if (!follow || c->resetWanted || c->stopped || c->waiting || c->intWanted || c->e) {
		nlg = 0;
		lake_cpu_runOpcode(c);
		if (follow) for (int i = 0; i < nlg; i++) if (lg[i].w & 1 && ramof(lg[i].a) >= 0) ram2[ramof(lg[i].a)] = lg[i].v;
		return;
	}
	const int dma = g->dma->dmaState, op = snes_read(g, (uint32_t)c->k << 16 | c->pc);
	const uint32_t from = (uint32_t)c->k << 16 | c->pc;
	from_cpu(c);
	nlg = rep = bad = 0;
	const uint64_t at = g->cycles;
	lake_cpu_runOpcode(c);
	const uint64_t took = g->cycles - at;
	const int copies = dma || g->dma->dmaState;
	w65_run(&T);
	compare_cpu(c, op, from);
	seen[(T.p >> 4 & 3) << 8 | op] = 1; steps[0]++;
	if (!copies && took < 100 && T.cyc) { cost[0] += took; ours[0] += (uint64_t)(1 - T.cyc); }
	if (dma) memcpy(ram2, g->ram, 0x20000);
}
int main(int argc, char **argv)
{
	if (argc == 3 && !strcmp(argv[1], "fuzz")) { g = 0; return fuzz(atoi(argv[2])); }
	if (argc < 4) return 2;
	FILE *f = fopen(argv[1], "rb");
	if (!f) return 2;
	const int len = (int)fread(image, 1, sizeof image, f);
	fclose(f);
	memcpy(rom, image, 0x80000);
	g = snes_init();
	smk_dsp_reset();
	snes_loadRom(g, image, len);
	R0 = g->cpu->read; W0 = g->cpu->write; I0 = g->cpu->idle; SR = g->apu->spc->read; SW = g->apu->spc->write;
	g->cpu->read = grd; g->cpu->write = gwr; g->apu->spc->read = gsr; g->apu->spc->write = gsw;
	pages();
	U.ram = aram2;
	const int first = atoi(argv[2]), last = atoi(argv[3]);
	int apart = 0;
	for (int n = 1; n <= last; n++) {
		const int b = (n >= 420 && n < 1560 && (n - 420) % 90 < 8) || n >= 1960;
		snes_setButtonState(g, 1, 0, b);
		snes_setButtonState(g, 1, 4, n >= 485 && n < 490);
		snes_setButtonState(g, 1, 6, n > 2300 && n % 50 < 12);
		if (n >= first && !follow && !g->apu->spc->step) { memcpy(ram2, g->ram, 0x20000); memcpy(aram2, g->apu->ram, 0x10000); follow = 1; }
		snes_runFrame(g);
		static int16_t s[1068];
		snes_setSamples(g, s, 534);
		if (follow && memcmp(ram2, g->ram, 0x20000)) { apart++; memcpy(ram2, g->ram, 0x20000); }
	}
	int k = 0, q = 0;
	for (int i = 0; i < 1024; i++) k += seen[i];
	for (int i = 0; i < 256; i++) q += sseen[i];
	printf("the game's frames %d to %d: %llu 65816 instructions (%d kinds), cycles %.2f%% of theirs; %llu SPC700 (%d kinds), %.2f%%; %d wrong, memory apart in %d frames\n", first, last,
		(unsigned long long)steps[0], k, 100.0 * (double)ours[0] / (double)cost[0], (unsigned long long)steps[1], q, 100.0 * (double)ours[1] / (double)cost[1], errors, apart);
	(void)now; (void)I0;
	return errors || apart;
}
