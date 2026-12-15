/*
 * The game on our own C64 emulator (firmware/common/c64, C64_GAME) on the Mac, without VICE.
 *   game_host compare giana.c64 ref.bin    the run VICE recorded (reference.py), same joystick, frame by
 *                                          frame: which bytes of RAM and VIC-II registers differ
 *   game_host play giana.c64 <frames> <out> [seed]    our own run, with a bot: prints what happens; <out>.st
 *                                          gets each frame's struct scopegame_state (shapes.js own), <out>.sid
 *                                          the SID writes (sid_wav.cpp)
 * The emulator is included, not linked: the hook at every instruction takes the frame where reference.py
 * took it, at the raster interrupt at line 65.
 */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static void trace_pc(uint16_t pc);
#define C64_TRACE_PC(pc) trace_pc(pc)
#include "c64.c"
#include "scopegame.h"

#define IRQ 0x1249
#define VIC_REGS 47

struct frame {                   /* ref.bin */
	uint8_t joy, line[2], cycle, vic[VIC_REGS], ram[65536];
};

static uint8_t *mem;
static struct frame *ref;
static int frames, at;
static int differ[65536], first[65536];
static int verbose;

static FILE *sid_log;
static int playing, frame_no;
static uint32_t frame_start;     /* cycles since the beginning */

void sid_out(uint8_t reg, uint8_t val, uint32_t cycle)
{
	if (sid_log) {
		uint32_t w[2] = {frame_start + cycle, (uint32_t)reg << 8 | val};

		fwrite(w, sizeof w, 1, sid_log);
	}
}

/* ---------------------------------------------------------------- our own run */

/* What the picture is made from, as scopevideo_line() in VICE takes it */
static scopegame_state_t beam_st, whole;

static void line(int l)
{
	unsigned screen = (unsigned)(vic_reg[0x18] & 0xf0) << 6, row = (unsigned)(l - 0x30) >> 3;

	if (l == 20) {
		memset(&beam_st, 0, sizeof beam_st);
		beam_st.bank = c64_vic_bank();
		memcpy(beam_st.mem, mem + 0xc000, 0x4000);
	}
	if (l < 20 || l > 251) return;
	if (l == 0x33 + 8 * SCOPEGAME_SKY) beam_st.sky = vic_reg[0x16];
	if (l == 0x33 + 8 * SCOPEGAME_ROW) {
		beam_st.vic[0x11] = vic_reg[0x11];
		beam_st.vic[0x16] = vic_reg[0x16];
		beam_st.vic[0x18] = vic_reg[0x18];
	}
	if (l >= 0x30 && row < 25 && (l & 7) == (vic_reg[0x11] & 7)) {
		memcpy(beam_st.mem + screen + row * 40, mem + 0xc000 + screen + row * 40, 40);
	}
	for (int i = 0; i < 8; i++) {
		uint8_t bit = (uint8_t)(1 << i);

		if ((vic_reg[0x15] & bit) && vic_reg[2 * i + 1] == l && !(beam_st.vic[0x15] & bit)) {
			unsigned p = screen + 0x3f8 + (unsigned)i;

			beam_st.vic[0x15] |= bit;
			beam_st.vic[0x10] |= vic_reg[0x10] & bit;
			beam_st.vic[0x1c] |= vic_reg[0x1c] & bit;
			beam_st.vic[2 * i] = vic_reg[2 * i];
			beam_st.vic[2 * i + 1] = vic_reg[2 * i + 1];
			beam_st.vic[0x27 + i] = vic_reg[0x27 + i];
			beam_st.mem[p] = mem[0xc000 + p];
		}
	}
	if (l == 251) whole = beam_st;
}

static unsigned seed;
static unsigned rnd(void) { return (seed = seed * 1103515245u + 12345u) >> 16 & 0x7fff; }

static int at_char(int x, int y) { return x >= 0 && x < 40 && y >= 0 && y < 25 ? mem[0xc800 + 40 * y + x] : 0; }

/* Right, and a jump where something is in the way (the bot of capture.py); fire outside a stage. With a
   seed also left, stops and jumps at random */
static uint8_t bot(void)
{
	static int hold, whim, len;
	int x = (vic_reg[0] - 24) / 8, y = (vic_reg[1] - 50) / 8, jump = 0;

	if (mem[0xc800 + 61] != '0') {
		if (frame_no % 10 == 0) c64_key((uint8_t)"CLOCK\r"[frame_no / 10 % 6]); /* a high score's name */
		return frame_no / 12 & 1 ? C64_FIRE : 0;
	}
	for (int d = 2; d < 5; d++) {
		int c = at_char(x + d, y + 2);

		jump |= (d < 4 && at_char(x + d, 22) == 0) || (d > 2 && c > 0 && c < 0xaa);
	}
	for (int i = 3; i < 8; i++) {
		int dx = vic_reg[2 * i] - vic_reg[0], dy = vic_reg[2 * i + 1] - vic_reg[1];

		jump |= (vic_reg[0x15] >> i & 1) && mem[0xcbf8 + i] != 0xc0 && dx >= 8 && dx < 44 && dy > -24 && dy < 24;
	}
	hold = hold > 0 ? hold - 1 : jump ? 26 : 0;
	if (seed) {
		if (--len < 0) { whim = (int)rnd() % 8; len = 10 + (int)rnd() % 50; }
		if (whim == 0) return C64_LEFT | (hold > 4 ? C64_UP : 0);
		if (whim == 1) return hold > 4 ? C64_UP : 0;
		if (whim == 2 && !hold) hold = 26;
	}
	return (uint8_t)(C64_RIGHT | (hold > 4 ? C64_UP : 0));
}

static int play(const struct c64_state *st, int n, const char *out)
{
	static scopegame_shape_t s[SCOPEGAME_MAX];
	char name[500], was[64] = "", now[64];
	FILE *f;
	int in_stage = 0, most = 0;

	snprintf(name, sizeof name, "%s.sid", out);
	sid_log = fopen(name, "wb");
	snprintf(name, sizeof name, "%s.st", out);
	f = fopen(name, "wb");
	if (!f || !sid_log) { perror(name); return 1; }
	playing = 1;
	c64_on_line(line);
	if (!c64_game_start(st)) { fprintf(stderr, "not a state\n"); return 1; }
	for (frame_no = 0; frame_no < n; frame_no++) {
		frame_start = (uint32_t)frame_no * frame_cycles;
		if (mem[0xc800 + 61] != '0') joy = bot(); /* (the other screens don't have the stages' interrupt) */
		if (!c64_game_frame(joy)) { printf("frame %d: CPU stopped at %04x\n", frame_no, cpu.pc); break; }
		int k = scopegame_shapes(&whole, s, SCOPEGAME_MAX);

		in_stage += k >= 0;
		most = k > most ? k : most;
		fwrite(&whole, sizeof whole, 1, f);
		if (k < 0 || mem[0xc800 + 70] < '0') strcpy(now, "no stage");
		else snprintf(now, sizeof now, "stage %c%c, lives %c%c, %s", mem[0xc800 + 69], mem[0xc800 + 70], mem[0xc800 + 61], mem[0xc800 + 62],
			mem[0xcc03] != 3 ? "punk" : "plain");
		if (strcmp(now, was)) printf("%6.1f s  %s\n", frame_no / 50., now);
		strcpy(was, now);
	}
	fclose(f);
	fclose(sid_log);
	printf("%d frames, %d in a stage, at most %d shapes\n", frame_no, in_stage, most);
	return 0;
}

/* ---------------------------------------------------------------- beside VICE's run */

static void trace_pc(uint16_t pc)
{
	if (playing) {
		if (pc == IRQ) joy = bot();
		return;
	}
	if (pc != IRQ || at >= frames) {
		return;
	}
	const struct frame *f = &ref[at];
	int n = 0, pos = (int)(CLK % frame_cycles), want = (f->line[0] | f->line[1] << 8) * 63 + f->cycle;

	for (int a = 2; a < 65536; a++) {
		if (mem[a] != f->ram[a]) {
			if (!differ[a]++) first[a] = at;
			n++;
		}
	}
	if (verbose && (n || pos != want)) {
		printf("frame %d: %d bytes, beam %+d cycles", at, n, pos - want);
		for (int a = 2, k = 0; a < 65536 && k < 12; a++) {
			if (mem[a] != f->ram[a]) { printf(" %04x:%02x/%02x", a, mem[a], f->ram[a]); k++; }
		}
		for (int r = 0; r < VIC_REGS; r++) {
			if (r != 0x11 && r != 0x12 && r != 0x19 && r != 0x1e && r != 0x1f && ((vic_reg[r] ^ f->vic[r]) & (r < 0x20 ? 0xff : 15))
				&& r != 0x16 && r != 0x18) printf(" $d0%02x:%02x/%02x", r, vic_reg[r], f->vic[r]);
		}
		printf("\n");
		verbose--;
	}
	joy = f->joy;
	at++;
}

static uint8_t *load(const char *name, long *size)
{
	FILE *f = fopen(name, "rb");
	uint8_t *d;

	if (!f) { perror(name); exit(1); }
	fseek(f, 0, SEEK_END);
	*size = ftell(f);
	rewind(f);
	d = malloc((size_t)*size);
	if (fread(d, 1, (size_t)*size, f) != (size_t)*size) exit(1);
	fclose(f);
	return d;
}

int main(int argc, char **argv)
{
	long size;

	if (argc < 4 || (strcmp(argv[1], "compare") && (strcmp(argv[1], "play") || argc < 5))) {
		fprintf(stderr, "usage: game_host compare giana.c64 ref.bin [lines] | play giana.c64 <frames> <out> [seed]\n");
		return 2;
	}
	uint8_t *st = load(argv[2], &size);

	if (argv[1][0] == 'p') {
		mem = c64_reset();
		memcpy(mem, st + sizeof(struct c64_state), 65536);
		seed = argc > 5 ? (unsigned)atoi(argv[5]) : 0;
		return play((const struct c64_state *)st, atoi(argv[3]), argv[4]);
	}

	ref = (struct frame *)load(argv[3], &size);
	frames = (int)(size / (long)sizeof *ref);
	verbose = argc > 4 ? atoi(argv[4]) : 0;
	mem = c64_reset();
	memcpy(mem, st + sizeof(struct c64_state), 65536);
	if (!c64_game_start((const struct c64_state *)st)) { fprintf(stderr, "not a state\n"); return 1; }
	for (int n = 0; n < frames + 5 && at < frames; n++) {
		if (!c64_game_frame(joy)) { printf("CPU stopped at %04x\n", cpu.pc); return 1; }
	}
	printf("%d of %d frames\n", at, frames);
	for (int a = 0; a < 65536; a++) {
		if (differ[a]) printf("%04x: %d frames, first %d\n", a, differ[a], first[a]);
	}
	return 0;
}
