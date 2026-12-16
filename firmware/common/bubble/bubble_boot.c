/* See bubble_boot.h */
#include "bubble_boot.h"

#include <stdbool.h>
#include <string.h>

#include "bubble_mem.h"
#include "d64.h"

#define BOOT_FRAMES 6000      /* 2 min of the C64's time; the one version tried needs 40 s */
#define STILL_BYTES 80        /* in a loop of so many bytes it waits for a key */
#define ROUND 150             /* frames for a round of the keys */

/* The keys, in turn, whenever the CPU stays in a small loop: the space bar (also typed, for GETIN: a cracker's
   screens; in a trainer it starts the game with all cheats off), RUN/STOP (leaves the instructions), 1 (one player,
   at the title). Until level 1 stands in memory: the player flies in, in his bubble */
static bool to_level1(const uint8_t *mem)
{
	int still = 0;
	uint16_t lo = 0, hi = 0;

	for (int f = 0; f < BOOT_FRAMES; f++) {
		const uint16_t pc = c64_pc();

		if (bubble_in_level(mem) && mem[BB_LEVEL] == 0 && mem[BB_PLAYER] == BB_ALIVE && mem[BB_MONSTER] == BB_ALIVE_MONSTER) {
			c64_keys(0);
			return true;
		}
		if (pc < lo) lo = pc;
		if (pc > hi) hi = pc;
		still = hi - lo < STILL_BYTES ? still + 1 : 0;
		if (!still) lo = hi = pc;
		const int k = still % ROUND;

		if (k == 20) c64_key(' ');
		c64_keys(k >= 20 && k < 35 ? C64_KEY_SPACE : k >= 60 && k < 75 ? C64_KEY_RUN_STOP : k >= 100 && k < 115 ? C64_KEY_1 : 0);
		if (!c64_game_frame(0)) return false;
	}
	return false;
}

enum bubble_boot_result bubble_boot(const uint8_t *d64, size_t len, uint8_t *state)
{
	enum bubble_boot_result r = BUBBLE_NO_PROGRAM;
	struct d64_dir dir;
	uint32_t n;

	if (!d64_open(&dir, d64, len)) return BUBBLE_NO_IMAGE;
	c64_on_line(NULL);
	while (d64_next(&dir, state, (uint32_t)BUBBLE_STATE_SIZE, &n)) {
		const uint8_t *mem = c64_reset();

		if (!c64_game_boot(state, n)) continue;
		r = BUBBLE_NO_LEVEL;
		if (!to_level1(mem)) continue;
		c64_game_save((struct c64_state *)state);
		memcpy(state + sizeof(struct c64_state), mem, 65536);
		return BUBBLE_OK;
	}
	return r;
}
