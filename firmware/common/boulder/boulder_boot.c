/* See boulder_boot.h */
#include "boulder_boot.h"

#include <stdbool.h>
#include <string.h>

#include "d64.h"
#include "boulder_mem.h"

#define READY_FRAMES 420     /* from power on to BASIC's READY. (it tests the memory first) */
#define TITLE_FRAMES 3000    /* a minute from RUN to the title */
#define DEMO_FRAMES 4000     /* and from there to its demo's cave: 20 s */

/* A C64 switched on, until it waits for a line of BASIC */
static uint8_t *power_on(const uint8_t *roms)
{
	struct c64_state off = {.pc = (uint16_t)(roms[0x3ffc] | roms[0x3ffd] << 8), .sp = 0xff, .p = 0x24};
	uint8_t *mem = c64_reset();

	memcpy(off.magic, "C64GAME2", 8);
	c64_game_roms(roms);
	if (!c64_game_start(&off)) return NULL;
	for (int i = 0; i < READY_FRAMES; i++) if (!c64_game_frame(0)) return NULL;
	return mem[0x2c] == 0x08 && mem[0x38] == 0xa0 ? mem : NULL;   /* BASIC's program starts at $0801, its memory ends at $A000 */
}

/* The title: its button would start a game */
static bool at_title(const uint8_t *mem)
{
	return mem[BD_TITLE] == 1 && mem[BD_DEMO] == 1 && mem[BD_CAVE_NO] == 1 && mem[BD_LEVEL] == 0 && (mem[1] & 7) >= 5;
}

/* LOAD and RUN, then F1 for the first title, until the one that starts a game */
static bool to_title(uint8_t *mem, const uint8_t *prg, uint32_t n)
{
	const unsigned end = 0x0801 + n - 2;

	if (n < 100 || prg[0] != 0x01 || prg[1] != 0x08 || end > 0xd000) return false;
	memcpy(mem + 0x0801, prg + 2, n - 2);
	for (int i = 0x2d; i <= 0x31; i += 2) { mem[i] = (uint8_t)end; mem[i + 1] = (uint8_t)(end >> 8); }   /* the variables behind it */
	memcpy(mem + 0x0277, "RUN\r", 4);   /* typed */
	mem[0xc6] = 4;
	for (int f = 1; f < TITLE_FRAMES; f++) {
		if (!c64_game_frame(0)) return false;
		if (!at_title(mem)) continue;
		if (mem[BD_FIRST]) mem[BD_F_KEY] = BD_KEY_F1;
		else return true;
	}
	return false;
}

/* The state plays without the ROMs and without a hand: its demo comes to a cave. And our own place is empty */
static bool plays(const uint8_t *state)
{
	uint8_t *mem = c64_reset();

	memcpy(mem, state + sizeof(struct c64_state), 65536);
	for (int i = BD_OURS_WAS; i < BD_OURS_MOVE + BD_W * BD_H; i++) if (mem[i]) return false;
	if (!c64_game_start((const struct c64_state *)state)) return false;
	for (int f = 0; f < DEMO_FRAMES; f++) {
		if (!c64_game_frame(0)) return false;
		if (boulder_in_cave(mem)) return true;
	}
	return false;
}

enum boulder_boot_result boulder_boot(const uint8_t *d64, size_t len, const uint8_t *roms, uint8_t *state)
{
	struct d64_dir dir;
	uint32_t n;

	c64_on_line(NULL);
	if (!power_on(roms)) return BOULDER_NO_ROMS;
	if (!d64_open(&dir, d64, len)) return BOULDER_NO_IMAGE;
	while (d64_next(&dir, state, (uint32_t)BOULDER_STATE_SIZE, &n)) {
		uint8_t *mem = power_on(roms);

		if (!mem || !to_title(mem, state, n)) continue;
		c64_game_save((struct c64_state *)state);
		memcpy(state + sizeof(struct c64_state), mem, 65536);
		if (plays(state)) return BOULDER_OK;
	}
	return BOULDER_NO_GAME;
}
