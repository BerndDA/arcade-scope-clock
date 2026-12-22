/* See frogger_boot.h */
#include "frogger_boot.h"

#include <stdbool.h>
#include <string.h>

#include "d64.h"
#include "frogger_mem.h"

#define READY_FRAMES 420     /* from power on to BASIC's READY. (it tests the memory first) */
#define TITLE_FRAMES 6000    /* 2 min for the way to the playfield; the one version tried needs 25 s */
#define KEY_EVERY 250        /* its title waits for a key */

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

/* LOAD and RUN, then a key now and then, until the first game begins */
static bool to_play(uint8_t *mem, const uint8_t *prg, uint32_t n)
{
	const unsigned end = 0x0801 + n - 2;

	if (n < 100 || prg[0] != 0x01 || prg[1] != 0x08 || end > 0xd000) return false;
	memcpy(mem + 0x0801, prg + 2, n - 2);
	for (int i = 0x2d; i <= 0x31; i += 2) { mem[i] = (uint8_t)end; mem[i + 1] = (uint8_t)(end >> 8); }   /* the variables behind it */
	memcpy(mem + 0x0277, "RUN\r", 4);   /* typed */
	mem[0xc6] = 4;
	for (int f = 1; f < TITLE_FRAMES; f++) {
		if (f % KEY_EVERY == 0) c64_key(' ');
		if (!c64_game_frame(0)) return false;
		if (frogger_in_play(mem) && (c64_vic(0x15) & 1) && c64_vic(1) == FR_START_Y) return true;
	}
	return false;
}

enum frogger_boot_result frogger_boot(const uint8_t *d64, size_t len, const uint8_t *roms, uint8_t *state)
{
	struct d64_dir dir;
	uint32_t n;

	c64_on_line(NULL);
	if (!power_on(roms)) return FROGGER_NO_ROMS;
	if (!d64_open(&dir, d64, len)) return FROGGER_NO_IMAGE;
	while (d64_next(&dir, state, (uint32_t)FROGGER_STATE_SIZE, &n)) {
		uint8_t *mem = power_on(roms);

		if (!mem || !to_play(mem, state, n)) continue;
		c64_game_save((struct c64_state *)state);
		memcpy(state + sizeof(struct c64_state), mem, 65536);
		memcpy(state + sizeof(struct c64_state) + 65536, roms, C64_ROMS_SIZE);
		return FROGGER_OK;
	}
	return FROGGER_NO_GAME;
}
