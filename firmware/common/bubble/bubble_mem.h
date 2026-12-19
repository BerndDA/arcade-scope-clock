/* Where the game keeps things in the C64's memory: what the start and the picture read */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

enum {
	BB_LEVEL = 0x10,        /* 0: level 1; $FF: the title */
	BB_BUSY = 0x20,         /* not 0: the way to a level, the player in his bubble */
	BB_PLAYER = 0xb2,       /* what the 8 figures do: two players, six monsters; these are hardware sprites */
	BB_MONSTER = 0xb4,
	BB_X = 0xba, BB_Y = 0xc2,   /* where they are, as the VIC-II counts */
	BB_BUBBLE = 0xca,       /* 18 bubbles, drawn into the characters: what each is; $FF: none */
	BB_BUBBLE_X = 0xaa0c, BB_BUBBLE_Y = 0xaa1e,
	BB_SCORE = 0x0400,      /* three bytes, two digits each; the screen shows a 0 behind them */
	BB_LIVES = 0x045a,
	BB_FRAME = 0x8520,      /* each figure's picture */
	BB_MAP = 0x8b00,        /* the level's characters, 40 a row, without anything that moves */
	BB_FIGURES = 8, BB_BUBBLES = 18,
	/* a player */
	BB_ALIVE = 0x01, BB_DYING = 0x0e, BB_BACK = 0x10,
	/* a monster */
	BB_ALIVE_MONSTER = 0x02, BB_KNOCKED = 0x0b, BB_FALLING = 0x0c, BB_ITEM = 0x12,
	/* a bubble: from 0 being blown, 4 floats, $18 with a monster inside, $34 bursts, $40 only its traces */
	BB_FLOATS = 0x04, BB_CAUGHT = 0x18, BB_BURSTS = 0x34, BB_GONE = 0x40,
	/* sprites: the player standing (to the right), a monster's walk (4 poses to the left, then 4 to the right),
	   from here on the big bubble a player comes in with; and their colours */
	BB_SPRITE_PLAYER = 0x60, BB_SPRITE_MONSTER = 0x73, BB_SPRITE_BIG_BUBBLE = 0xd1,
	BB_GREEN = 5, BB_GREY = 12,
	/* the map's characters */
	BB_STONE = 0x10, BB_WALL = 0x11, BB_WALL_END = 0x14,
};

/* A level is in memory: its walls stand at both sides in every row but the first, where the number is. (The title
   and the cracker's screens don't have them) */
static inline bool bubble_in_level(const uint8_t *mem)
{
	if (mem[BB_LEVEL] >= 100) return false;
	for (int y = 1; y < 25; y++) {
		const uint8_t *row = mem + BB_MAP + 40 * y;

		if (row[0] < BB_WALL || row[0] > BB_WALL_END || row[30] < BB_WALL || row[30] > BB_WALL_END) return false;
	}
	return true;
}
