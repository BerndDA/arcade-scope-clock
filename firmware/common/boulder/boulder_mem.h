/* Where BOULDER DASH keeps its cave, its text line and its keys in the C64's memory */
#pragma once

#include <stdbool.h>
#include <stdint.h>

enum {
	BD_W = 40, BD_H = 22,
	BD_CAVE = 0x0850,        /* 40 x 22 tiles, a byte each */
	BD_CAVE_NO = 0x5d,       /* 1: A, to 16: P; at the title the one chosen */
	BD_LEVEL = 0x5e,         /* 0 to 4 */
	BD_LINE = 0x46,          /* the line of text above the cave: where its 20 characters are */
	BD_DEMO = 0xa2,          /* 1: nobody has pressed the button, it shows its own demo */
	BD_FIRST = 0xa3,         /* not 0: the first title, which waits for F1 */
	BD_F_KEY = 0xfb, BD_KEY = 0xfc,   /* what its interrupt saw on the keyboard */
	BD_KEY_F1 = 0xef, BD_KEY_RUN_STOP = 0x7f,   /* RUN/STOP: gives up the cave, for a life */
	BD_TITLE = 0xce,         /* 1: the title, 0: a cave */
	BD_MEN = 0x9858,         /* lives, a character of the line PLAYER 1, 3 MEN */
	/* tiles; many have a second code while the game has moved them in this round already */
	BD_SPACE = 0x00, BD_EARTH = 0x01, BD_BRICK = 0x02, BD_MAGIC = 0x03, BD_HIDDEN_EXIT = 0x04, BD_EXIT = 0x05,
	BD_STEEL = 0x07, BD_FIREFLY = 0x08, BD_BOULDER = 0x10, BD_DIAMOND = 0x14, BD_BANG = 0x1b, BD_BANG_END = 0x24,
	BD_HATCH = 0x25, BD_HATCH_END = 0x28, BD_BUTTERFLY = 0x30, BD_ROCKFORD = 0x38, BD_AMOEBA = 0x3a,
	/* the line's characters: ASCII less $20, and the diamond */
	BD_CH_DIAMOND = 0x3c,
	/* 8 KB the game never touches, all zero: our own maps, the cave as it was and what glides there */
	BD_OURS_WAS = 0xb000, BD_OURS_MOVE = 0xb400,
};

/* A cave is in memory, not the garbage before one is built: steel all round (the exit may be in it) */
static inline bool boulder_in_cave(const uint8_t *mem)
{
	const uint8_t *c = mem + BD_CAVE;

	if (mem[BD_TITLE]) return false;
	for (int x = 0; x < BD_W; x++) if (c[x] != BD_STEEL || c[BD_W * (BD_H - 1) + x] != BD_STEEL) return false;
	for (int y = 1; y < BD_H - 1; y++) {
		const uint8_t a = c[BD_W * y], b = c[BD_W * y + BD_W - 1];

		if ((a != BD_STEEL && a != BD_HIDDEN_EXIT && a != BD_EXIT) || (b != BD_STEEL && b != BD_HIDDEN_EXIT && b != BD_EXIT)) return false;
	}
	return true;
}
