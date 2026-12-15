/* See giana_boot.h */
#include "giana_boot.h"

#include <stdbool.h>
#include <string.h>

#define BOOT_FRAMES 4000      /* 80 s of the C64's time; the one version tried needs 26 */
#define STILL_FRAMES 20       /* in a loop of so many bytes: the space bar, and again 3 s later */
#define STILL_AGAIN 150
#define STILL_BYTES 24

/* ---------------------------------------------------------------- the disk */

/* Where a sector is in the image; -1: not on the disk */
static long sector(size_t len, int track, int sec)
{
	long n = 0;

	if (track < 1 || track > 40) return -1;
	for (int t = 1; t <= track; t++) {
		const int there = t < 18 ? 21 : t < 25 ? 19 : t < 31 ? 18 : 17;

		if (t == track && sec >= there) return -1;
		n += t == track ? sec : there;
	}
	return (size_t)(n + 1) * 256 <= len ? n * 256 : -1;
}

/* A file's chain of sectors, as one piece; 0: broken, or too long for a C64 */
static uint32_t read_file(const uint8_t *d64, size_t len, int track, int sec, uint8_t *out, uint32_t max)
{
	uint32_t n = 0;

	while (track) {
		const long at = sector(len, track, sec);

		if (at < 0) return 0;
		const uint8_t *b = d64 + at;
		const uint32_t have = b[0] ? 254 : b[1] > 1 ? (uint32_t)b[1] - 1 : 0;

		if (n + have > max) return 0;   /* (a chain that bites its tail ends here too) */
		memcpy(out + n, b + 2, have);
		n += have;
		track = b[0];
		sec = b[1];
		if (!have) break;
	}
	return n;
}

/* ---------------------------------------------------------------- to stage 1 */

/* Fire, again and again (it starts the game at the title), and the space bar whenever the CPU stays in a
   small loop (the cracker's screen waits for it; unpackers don't look), until the status line shows three
   lives and stage 1. On the way there the state at the title is taken, when it has just come and fire isn't
   pressed; without a title that is known, the one at stage 1 */
static void take(const uint8_t *mem, uint8_t *state)
{
	c64_game_save((struct c64_state *)state);
	memcpy(state + sizeof(struct c64_state), mem, 65536);
}

static bool to_stage1(const uint8_t *mem, uint8_t *state)
{
	int still = 0, space = 0;
	bool titled = false;
	bool fire = false;
	uint16_t lo = 0, hi = 0;

	for (int f = 0; f < BOOT_FRAMES; f++) {
		const bool stage = mem[0xc83d] == '0' && mem[0xc83e] == '3' && mem[0xc845] == '0' && mem[0xc846] == '1';
		const uint16_t pc = c64_pc();

		if (stage) {
			if (!titled) take(mem, state);
			return true;
		}
		if (!titled && memcmp(mem + 0xc802, "\x10\x12\x05\x13\x13", 5) == 0 && !fire && !space) {   /* PRESS 1 FOR ONE */
			take(mem, state);
			titled = true;
		}
		if (pc < lo) lo = pc;
		if (pc > hi) hi = pc;
		still = hi - lo < STILL_BYTES ? still + 1 : 0;
		if (!still) lo = hi = pc;
		space = space ? space - 1 : still % STILL_AGAIN == STILL_FRAMES ? 15 : 0;
		c64_space(space > 0);
		fire = !space && (f / 12 & 1);
		if (!c64_game_frame(fire ? C64_FIRE : 0)) return false;
	}
	return false;
}

enum giana_boot_result giana_boot(const uint8_t *d64, size_t len, uint8_t *state)
{
	enum giana_boot_result r = GIANA_NO_PROGRAM;
	int track = 18, sec = 1;

	if (len < 174848 || len > 206114 || d64[sector(len, 18, 0) + 2] != 'A') return GIANA_NO_IMAGE;
	c64_on_line(NULL);
	for (int dir = 0; track && dir < 19; dir++) {   /* the directory's sectors, 8 files each */
		const long at = sector(len, track, sec);

		if (at < 0) break;
		for (int i = 0; i < 8; i++) {
			const uint8_t *e = d64 + at + 32 * i;

			if ((e[2] & 0x87) != 0x82) continue;   /* a program, closed */
			const uint32_t n = read_file(d64, len, e[3], e[4], state, (uint32_t)GIANA_STATE_SIZE);   /* (room enough) */
			const uint8_t *mem = c64_reset();

			if (!c64_game_boot(state, n)) continue;
			r = GIANA_NO_STAGE;
			if (!to_stage1(mem, state)) continue;
			return GIANA_OK;
		}
		track = d64[at];
		sec = d64[at + 1];
	}
	return r;
}
