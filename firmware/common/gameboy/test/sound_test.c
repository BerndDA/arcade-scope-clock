/*
 * The Game Boy's sound on a SID (gb2sid.c), on the host.
 *   sound_test check                        notes, envelopes, drums: what the SID gets
 *   sound_test play ROM OUT SECONDS [BUTTONS@FRAME ...] [ADDR=VAL@FRAME ...]
 *        OUT.raw: the Game Boy's own sound (16 bit, 48 kHz); OUT.sid: the SID's writes, "microsecond reg val" a
 *        line, for sound.js. BUTTONS as in gameboy_test, held for 6 frames; ADDR=VAL (hex): into its memory, for 10 frames
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "../gameboy.c"

enum { SAW = 0x20, PULSE = 0x40, NOISE = 0x80 };
static int fails;
#define CHECK(cond, ...) do { if (!(cond)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static FILE *sidfile;
static uint8_t sid[32];
static uint32_t last, gates[3], frame0;   /* the running frame's start, as the controller takes it */
static void emit(void *ctx, uint32_t at, uint8_t reg, uint8_t val)
{
	(void)ctx;
	CHECK((int32_t)(at - last) >= 0, "a write before the last");
	CHECK(!sidfile || (int32_t)(at - frame0) >= 0, "a write before its frame");
	CHECK(reg < 25, "register %d", reg);
	last = at;
	if (reg % 7 == 4 && reg < 21 && (val & 1) && !(sid[reg] & 1)) gates[reg / 7]++;
	sid[reg] = val;
	if (sidfile) fprintf(sidfile, "%.0f %d %d\n", (double)at * 1e6 / GB2SID_HZ, reg, val);
}

#define MS(n) ((uint32_t)((n) * 4194.304))
static double hz(int v) { return (sid[7 * v] | sid[7 * v + 1] << 8) * 1000000.0 / 16777216.0; }

static void check(void)
{
	static struct gb2sid t;
	#define W(r, v, ms) gb2sid_write(&t, (r) - 0x10, v, MS(ms))
	#define PLAYS(v, w) ((sid[7 * (v) + 4] & 0xF1) == ((w) | 1))
	gb2sid_init(&t, 1000000, emit, NULL, 0);
	W(0x11, 0x80, 1); W(0x12, 0x62, 1); W(0x13, 0xD6, 1); W(0x14, 0x86, 1);       /* 440 Hz, falling from 6 */
	CHECK(PLAYS(0, PULSE) && fabs(hz(0) - 131072.0 / (2048 - 0x6D6)) < 1 && sid[3] == 8 && sid[6] == 0x60, "a pulse: %.1f Hz", hz(0));
	gb2sid_tick(&t, MS(100));
	CHECK(PLAYS(0, PULSE) && (sid[6] >> 4 == 3), "its envelope: %d after 100 ms", sid[6] >> 4);
	gb2sid_tick(&t, MS(250));
	CHECK(!(sid[4] & 1), "its end");
	W(0x16, 0x80, 260); W(0x17, 0xF0, 260); W(0x18, 0, 260); W(0x19, 0x87, 260);
	W(0x1A, 0x80, 260); W(0x1C, 0x20, 260);
	for (int i = 0; i < 16; i++) W(0x30 + i, i < 8 ? 0xFF : 0, 260);              /* a square as the wave */
	W(0x1E, 0x87, 260);
	CHECK(PLAYS(1, PULSE) && PLAYS(2, PULSE) && sid[17] == 8 && fabs(hz(2) - 256) < 1, "the wave as a square: %.0f Hz", hz(2));
	W(0x20, 0x3A, 300); W(0x21, 0xF0, 300); W(0x22, 0x33, 300); W(0x23, 0xC0, 300);
	CHECK(PLAYS(0, NOISE) && PLAYS(1, PULSE), "a drum in the silent voice");
	gb2sid_tick(&t, MS(330));
	CHECK(!(sid[4] & 1), "a drum ends by its length");
	W(0x12, 0x40, 340); W(0x14, 0x86, 340);                                       /* now all three sound */
	W(0x23, 0xC0, 350);
	CHECK(PLAYS(0, NOISE) && PLAYS(1, PULSE) && PLAYS(2, PULSE), "a drum in the quieter pulse's");
	gb2sid_tick(&t, MS(380 + 260));
	CHECK(PLAYS(0, PULSE) && sid[6] == 0x40, "and that goes on");
	W(0x23, 0x80, 700); W(0x14, 0x86, 710);
	CHECK(PLAYS(0, NOISE), "a new note waits for a drum");
	W(0x14, 0x86, 760);
	CHECK(PLAYS(0, PULSE), "but not for a long one");
	for (int i = 0; i < 16; i++) W(0x30 + i, (uint8_t)((i % 8 * 2) << 4 | (i % 8 * 2 + 1)), 770);   /* a ramp, twice */
	W(0x1E, 0x87, 770);
	CHECK(PLAYS(2, SAW) && fabs(hz(2) - 512) < 1, "two ramps as a saw an octave up: %02X %.0f Hz", sid[18], hz(2));
	CHECK((gb2sid_read(&t, 0x16, MS(771)) & 0x8F) == 0x8F, "NR52: all four on: %02X", gb2sid_read(&t, 0x16, MS(771)));
	W(0x10, 0x11, 800); W(0x13, 0x00, 800); W(0x14, 0x84, 800);
	gb2sid_tick(&t, MS(900));
	CHECK(!(sid[4] & 1), "a sweep off the top ends the note");
	W(0x26, 0x00, 910);
	CHECK(!(sid[4] & 1) && !(sid[11] & 1) && !(sid[18] & 1), "switched off");
	/* Anything at all, across the time's wrap */
	uint32_t x = 1, at = 0xFFF00000u;
	last = at;
	gb2sid_init(&t, 985248, emit, NULL, at);
	for (int i = 0; i < 2000000; i++) {
		x = x * 1664525u + 1013904223u;
		at += x >> 20;
		gb2sid_write(&t, (int)(x >> 8 & 0x3F) % 0x30, (uint8_t)(x >> 14 & (x & 1 ? 0xFF : 0x87)), at);
	}
	printf(fails ? "%d wrong\n" : "sound: ok\n", fails);
}

/* ---- the Game Boy's own: naive, 16 times oversampled; notes and volumes are gb2sid's */
static float own(void)
{
	static double ph[3];
	static double nph;
	static uint16_t lfsr = 0x7FFF;
	static float dc;
	float sum = 0.0f;
	const uint8_t *r = snd->gb;
	for (int o = 0; o < 16; o++) {
		const double dt = 1.0 / (48000.0 * 16);
		for (int k = 0; k < 4; k++) {
			const struct gb2sid_channel *c = &snd->ch[k];
			if (!c->on || !(r[0x16] & 0x80) || !((r[0x15] >> k | r[0x15] >> (k + 4)) & 1)) continue;
			float s = 0.0f;
			if (k < 3) {
				ph[k] += (k == 2 ? 65536.0 : 131072.0) / (2048 - (r[5 * k + 3] | (r[5 * k + 4] & 7) << 8)) * dt;
				ph[k] -= floor(ph[k]);
			}
			if (k < 2) {
				static const double duty[4] = {0.125, 0.25, 0.5, 0.75};
				s = (ph[k] < duty[r[5 * k + 1] >> 6] ? 1.0f : 0.0f) * c->vol / 15.0f;
			} else if (k == 2) {
				const int i = (int)(ph[2] * 32);
				static const float part[4] = {0, 1, 0.5f, 0.25f};
				s = (float)(i & 1 ? r[0x20 + i / 2] & 15 : r[0x20 + i / 2] >> 4) / 15.0f * part[r[0x0C] >> 5 & 3];
			} else {
				nph += 524288.0 / (r[0x12] & 7 ? 2.0 * (r[0x12] & 7) : 1.0) / (1 << (r[0x12] >> 4)) * dt;
				while (nph >= 1.0) {
					nph -= 1.0;
					const uint16_t b = (lfsr ^ lfsr >> 1) & 1;
					lfsr = (uint16_t)(lfsr >> 1 | b << 14);
					if (r[0x12] & 8) lfsr = (uint16_t)((lfsr & ~0x40) | b << 6);
				}
				s = (lfsr & 1 ? 0.0f : 1.0f) * c->vol / 15.0f;
			}
			sum += s;
		}
	}
	sum /= 16;
	dc += (sum - dc) * 0.001f;
	return (sum - dc) * 0.25f;
}

static FILE *raw;
static uint32_t sampled;
static uint64_t mem[0x10000 / 8];
static void line(const uint8_t *s, int y) { (void)s; (void)y; }
/* Up to now, before a write changes anything; the ticks between are gb2sid's own */
static void sample(uint32_t to)
{
	while ((double)sampled * GB2SID_HZ / 48000.0 < to) {
		gb2sid_tick(snd, (uint32_t)((double)sampled * GB2SID_HZ / 48000.0));
		const int16_t v = (int16_t)lrintf(own() * 32767.0f);
		fwrite(&v, 2, 1, raw);
		sampled++;
	}
}

static int play_rom(int argc, char **argv)
{
	static uint8_t rom_data[0x800000];
	char name[400];
	FILE *f = fopen(argv[2], "rb");
	if (!f) { perror(argv[2]); return 1; }
	const uint32_t n = (uint32_t)fread(rom_data, 1, sizeof rom_data, f);
	fclose(f);
	const char *e = gameboy_init(mem, sizeof mem, rom_data, n, line);
	if (e) { printf("%s\n", e); return 1; }
	snprintf(name, sizeof name, "%s.raw", argv[3]);
	raw = fopen(name, "wb");
	snprintf(name, sizeof name, "%s.sid", argv[3]);
	sidfile = fopen(name, "w");
	gameboy_sound(1000000, emit);
	const int frames = (int)(atof(argv[4]) * 59.7275);
	uint32_t most = 0;
	for (int i = 1; i <= frames; i++) {
		uint8_t b = 0;
		for (int a = 5; a < argc; a++) {
			const char *at = strchr(argv[a], '@');
			if (!at) continue;
			const int when = atoi(at + 1);
			if (strchr(argv[a], '=')) {
				if (i >= when && i < when + 10) __gb_write(gb, (uint_fast16_t)strtoul(argv[a], NULL, 16), (uint8_t)strtoul(strchr(argv[a], '=') + 1, NULL, 16));
			} else if (i >= when && i < when + 6)
				for (const char *p = argv[a]; p < at; p++) {
					static const char keys[] = "ABsSRLUD";
					const char *q = strchr(keys, *p);
					if (q) b |= (uint8_t)(1u << (q - keys));
				}
		}
		gameboy_buttons(b);
		const uint32_t before = snd->writes;
		frame0 = gameboy_frame_start();
		gb->display.lcd_draw_line = NULL;
		gb->gb_frame = false;
		while (!gb->gb_frame) {
			__gb_step_cpu(gb);
			sample(gameboy_cycle());
		}
		frame_at += LCD_FRAME_CYCLES;
		last_at = frame_at;
		gb2sid_tick(snd, last_at);
		if (snd->writes - before > most) most = snd->writes - before;
	}
	fclose(raw);
	fclose(sidfile);
	printf("%u SID writes (%.0f a second, at most %u a frame), %u drums, %u of them in a voice that sounded\n", snd->writes, snd->writes / atof(argv[4]), most, snd->drums, snd->borrowed);
	return fails != 0;
}

int main(int argc, char **argv)
{
	if (argc > 4 && !strcmp(argv[1], "play")) return play_rom(argc, argv);
	check();
	return fails != 0;
}
