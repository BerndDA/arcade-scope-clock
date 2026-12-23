/* The sound chip over the bus: `link rom.sfc theirs.bin FRAMES [fault]`: our console's game (game.h), its sound chip
 * once directly and once over slink.c, a write every 5 us at best. fault: 1: one of 500 writes lost; 2: one doubled; 3: the
 * SIDKick starts anew after 40 s, and hears nothing for one second (each fault ends 45 s before the end) */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../console.h"
#include "../slink.h"
#include "game.h"

#define FRAME_US 16639u
#define LEAD 1000u

static uint8_t rom[0x80000 + 4], ram[0x20000 + 4], vram[0x10000 + 4], aram[0x10000 + 4], ipl[64], had[0x10000];
static struct console con;
static struct schip direct, far;
static uint8_t direct_ram[0x10000], far_ram[0x10000];
static struct slink_tx tx;
static struct slink_rx rx;
static uint32_t frame_us, frame_t, bus_us, last_due, bad;
static int fault;
static bool faults;
static uint32_t writes, in_frame, most_in_frame, late, backwards, lost, resets, kon[2], commands;
static uint64_t far_n, direct_n;
static uint32_t race;
static int16_t *a, *b;
static bool sent[128][256];

static uint32_t seed = 7;
static uint32_t rnd(void) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }
static uint64_t sample(uint32_t us) { return (uint64_t)us * 534 / FRAME_US; }
static void far_to(uint32_t us) { const uint64_t s = sample(us); if (s > far_n) { schip_run(&far, b + 2 * far_n, (int)(s - far_n)); far_n = s; } }

/* A write arrives */
static void hear(uint8_t adr, uint8_t val)
{
	const uint8_t sel = rx.sel;
	const enum slink_event e = slink_heard(&rx, adr, val);
	if (e == SLINK_IS_RESET) { resets++; return; }
	if (e != SLINK_NONE) { commands++; return; }
	if ((adr & 0x18) == 8 && sel < 128 && far.reg[sel] == val) {
		kon[1] += sel == 0x4C && far.v[0].kon | far.v[1].kon | far.v[2].kon | far.v[3].kon | far.v[4].kon | far.v[5].kon | far.v[6].kon | far.v[7].kon;
	}
}
static void out(uint32_t us, uint8_t adr, uint8_t val)
{
	if ((int32_t)(us - last_due) < 0) backwards++;
	last_due = us;
	bus_us = (int32_t)(us - bus_us) > 5 ? us : bus_us + 5;
	if (bus_us - us > late) late = bus_us - us;
	writes++; in_frame++;
	if (adr >= 0x18 && val > 0x7F) bad++;           /* a command of the SIDKick's own firmware */
	far_to(bus_us);
	if (faults && fault == 1 && rnd() % 500 == 0) { lost++; return; }
	if (faults && fault == 3 && far_n / 32000 >= 40 && far_n / 32000 < 41) {
		if (!lost++) { memset(far_ram, 0, sizeof far_ram); schip_reset(&far, far_ram); slink_listen(&rx, &far); }
		return;
	}
	hear(adr, val);
	if (faults && fault == 2 && rnd() % 500 == 0) { lost++; hear(adr, val); }
}

static void direct_to(uint64_t s) { if (s > direct_n) { schip_run(&direct, a + 2 * direct_n, (int)(s - direct_n)); direct_n = s; } }
static void written(struct console *c, uint32_t t, uint8_t adr, uint8_t val)
{
	(void)c;
	const uint32_t us = frame_us + (uint32_t)((int32_t)(t - frame_t) * (int32_t)FRAME_US / 534);
	direct_to(sample(us));
	schip_write(&direct, adr, val);
	kon[0] += adr == 0x4C && val;
	sent[adr & 127][val] = true;
	slink_dsp(&tx, us, adr, val);
}

int main(int argc, char **argv)
{
	if (argc < 4) return 2;
	FILE *f = fopen(argv[1], "rb"), *g = fopen(argv[2], "rb");
	const int n = atoi(argv[3]);
	fault = argc > 4 ? atoi(argv[4]) : 0;
	if (!f || !g || fread(rom, 1, 0x80000, f) != 0x80000 || fread(ipl, 1, 64, g) != 64) return 2;
	a = calloc((size_t)n * 534 + 4000, 4); b = calloc((size_t)n * 534 + 4000, 4);
	con.rom = rom; con.ram = ram; con.vram = vram; con.aram = aram;
	schip_reset(&direct, direct_ram);
	schip_reset(&far, far_ram);
	slink_listen(&rx, &far);
	frame_us = bus_us = last_due = LEAD;
	slink_start(&tx, aram, out, LEAD);
	memset(spc_dirty, 0, sizeof spc_dirty);
	con_reset(&con, ipl);
	con_dsp = written;
	uint32_t unmarked = 0, apart_reg = 0, apart_ram = 0, last_apart = 0, wrong = 0, bytes = 0;
	uint64_t behind = 0;
	for (int i = 1; i <= n; i++) {
		faults = fault && i < n - 45 * 60;
		in_frame = 0;
		frame_t = con_dsp_time(&con);
		slink_frame(&tx, frame_us, FRAME_US, spc_dirty);
		con_frame(&con, keys(i));
		frame_us += FRAME_US;
		slink_until(&tx, frame_us - 1);
		far_to(frame_us); direct_to(sample(frame_us));
		if (i > n - 1000) race += in_frame;
		if (in_frame > most_in_frame) most_in_frame = in_frame;
		/* what changed was marked; the far RAM is the same where nothing is on its way and no echo is */
		int d = 0;
		for (int k = 0; k < 0x10000; k++) {
			if ((k & 0xFFC0) != 0xFFC0 && had[k] != aram[k]) { bytes++; if (!(spc_dirty[k >> 10] >> (k >> 5 & 31) & 1) && k >= 0x200) unmarked++; direct_ram[k] = had[k] = aram[k]; }
			const int line = k >> 5, from = tx.reg[0x6D] * 8, len = (tx.reg[0x7D] & 15) * 64;
			if (k < 0x200 || (k & 0xFFC0) == 0xFFC0 || ((line - from) & 2047) < (len ? len : 1) || spc_dirty[line >> 5] >> (line & 31) & 1 || (tx.todo[line >> 5] | tx.held[line >> 5]) >> (line & 31) & 1 || (tx.busy && tx.line == line)) continue;
			d += far_ram[k] != aram[k];
		}
		for (int k = 0; k < 128; k++) { d += k != 0x4C && k != 0x7C && far.reg[k] != direct.reg[k] && i > 200; if (far.reg[k] != direct.reg[k]) apart_reg++; if (far.reg[k] && !sent[k][far.reg[k]] && k != 0x6C) wrong++; }
		if (d) { apart_ram++; last_apart = (uint32_t)i; }
		behind += (uint64_t)d;
	}
	/* as loud, 20 ms by 20 ms, in the last 40 s (the faults are over) and altogether */
	int blocks[2] = { 0 }, off[2] = { 0 };
	for (uint64_t s = 0; s + 640 <= direct_n; s += 640) {
		double p = 0, q = 0;
		for (uint64_t k = 2 * s; k < 2 * (s + 640); k++) { p += a[k] * (double)a[k]; q += b[k] * (double)b[k]; }
		p = sqrt(p / 1280); q = sqrt(q / 1280);
		const bool end = s > direct_n - 40 * 32000, is = fabs(p - q) > 60 && (p > 1.25 * q || q > 1.25 * p);
		if (p < 30 && q < 30) continue;
		blocks[0]++; off[0] += is; blocks[1] += end; off[1] += end && is;
	}
	static const char *const what[4] = { "nothing lost", "one of 500 lost", "one of 500 doubled", "started anew" };
	printf("over the bus, %s: %u writes (%.0f a frame, in the race %u, at most %u), %u us late at most, %u faults, %u noticed; notes %u, %u; "
		"registers or RAM apart in %u frames, the last %d; louder or quieter in %d of %d parts, at the end %d of %d\n",
		what[fault], writes, (double)writes / n, race / 1000, most_in_frame, late, lost, rx.gaps + rx.doubled, kon[0], kon[1], apart_ram, (int)last_apart, off[0], blocks[0], off[1], blocks[1]);
	if (argc > 5) { FILE *o = fopen(argv[5], "wb"); fwrite(b, 4, far_n, o); fclose(o); }
	int fail = 0;
#define MUST(x) do { if (!(x)) { printf("  wrong: %s\n", #x); fail = 1; } } while (0)
	MUST(!unmarked); MUST(!backwards); MUST(!bad); MUST(!wrong); MUST(!commands); MUST(resets >= 1);
	MUST(fault || (!apart_ram && !rx.gaps && !rx.doubled && kon[0] == kon[1]));
	MUST(last_apart < (uint32_t)n - 45 * 60 + 12 * 60);     /* healed 12 s after the last fault */
	MUST(fault == 1 || fault == 3 || off[0] * 100 <= blocks[0]);     /* (a note lost comes only with the next) */
	(void)apart_reg; (void)behind; (void)bytes;
	/* the same note twice is two notes; the same volume twice is one write */
	const uint32_t twice = writes;
	slink_dsp(&tx, frame_us, 0x4C, 3); slink_dsp(&tx, frame_us, 0x4C, 3); MUST(writes == twice + 4);
	slink_dsp(&tx, frame_us, 0x0C, 9); slink_dsp(&tx, frame_us, 0x0C, 9); MUST(writes == twice + 6);
	/* one to six lost in a row (more can look like none, slink.h): a value never lands in another register, a byte never in another place */
	static uint8_t zero[0x10000];
	static struct schip chip;
	struct slink_rx r;
	uint32_t strange = 0, landed = 0;
	schip_reset(&chip, zero);
	slink_listen(&r, &chip);
	uint8_t q = 0;
	for (int k = 0, lose = 0, heard = 0; k < 2000000; k++) {
		/* the value tells the register, the byte its place */
		const uint8_t a = rnd() % 0x4C;
		const uint32_t line = rnd() & 2047, len = rnd() % 33;
		uint8_t w[40][2]; int m = 0;
		if (rnd() & 1) { w[m][0] = 0; w[m++][1] = a; w[m][0] = 8; w[m++][1] = (uint8_t)(a ^ 0x55); }
		else {
			w[m][0] = 0x18; w[m++][1] = (uint8_t)(line >> 6); w[m][0] = 0x18; w[m++][1] = (uint8_t)((line & 63) | 0x40);
			for (uint32_t z = 0; z < len; z++) { w[m][0] = 0x10; w[m++][1] = (uint8_t)((line * 32 + z) * 167 >> 3 | 1); }
		}
		for (int z = 0; z < m; z++, q = (q + 1) & 7) {
			if (!lose && heard && rnd() % 60 == 0) { lose = 1 + (int)(rnd() % 6); heard = 0; }
			if (lose) { lose--; continue; }
			heard = 1;
			slink_heard(&r, w[z][0] | q, w[z][1]);
			if (w[z][0] == 8 && r.sel < 0x4C && chip.reg[r.sel] && chip.reg[r.sel] != (r.sel ^ 0x55)) strange++;    /* (at once: the next right one hides it) */
		}
	}
	for (int k = 0; k < 0x4C; k++) { strange += chip.reg[k] && chip.reg[k] != (k ^ 0x55); landed += chip.reg[k] == (k ^ 0x55); }
	for (uint32_t k = 0; k < 0x10000; k++) { strange += zero[k] && zero[k] != (uint8_t)(k * 167 >> 3 | 1); landed += zero[k] != 0; }
	if (strange || landed < 60000) printf("  lost in a row: %u in a strange place, %u landed\n", strange, landed);
	MUST(!strange && landed > 60000);
	/* the ways out, and the loader's word */
	uint32_t st = 0; bool said = false;
	for (int k = 0; k < 40; k++) said |= slink_word(&st, 0x19u + (uint32_t)(k / 9 % 4), (uint32_t)"SNES"[k / 9 % 4]);
	MUST(said);
	st = 0; said = false;
	for (int k = 0; k < 10000000; k++) said |= slink_word(&st, k & 1 ? 0x19 + rnd() % 4 : rnd() & 31, rnd() & 255);
	MUST(!said);
	const uint32_t was = commands;
	hear(0x1F, 0xFC); MUST(commands == was); MUST(slink_heard(&rx, 0x1F, 0xF9) == SLINK_TO_SID);
	slink_command(&tx, frame_us + 1000, SLINK_BOOT); MUST(commands == was + 1);
	return fail;
}
