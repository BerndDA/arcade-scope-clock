/* See giana_boot.h */
#include "giana_boot.h"

#include <stdbool.h>
#include <string.h>

#include "d64.h"

#define BOOT_FRAMES 4000      /* 80 s of the C64's time; the one version tried needs 26 */
#define STILL_FRAMES 20       /* in a loop of so many bytes: the space bar, and again 3 s later */
#define STILL_AGAIN 150
#define STILL_BYTES 24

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
	struct d64_dir dir;
	uint32_t n;

	if (!d64_open(&dir, d64, len)) return GIANA_NO_IMAGE;
	c64_on_line(NULL);
	while (d64_next(&dir, state, (uint32_t)GIANA_STATE_SIZE, &n)) {   /* (room enough) */
		const uint8_t *mem = c64_reset();

		if (!c64_game_boot(state, n)) continue;
		r = GIANA_NO_STAGE;
		if (to_stage1(mem, state)) return GIANA_OK;
	}
	return r;
}
