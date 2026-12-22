/* Where FROGGER keeps its picture in the C64's memory: what the start, the demo's player and our picture read */
#pragma once

#include <stdbool.h>
#include <stdint.h>

enum {
	FR_SCREEN = 0x8800,     /* 40 characters a row; the lanes move by one character at a time */
	FR_POINTERS = 0x8bf8,   /* the sprites' */
	/* the text in row 0: "SCORE:0000000    LIVES:3       TIME:28" */
	FR_SCORE = FR_SCREEN + 6, FR_LIVES = FR_SCREEN + 23, FR_TIME = FR_SCREEN + 36,
	/* characters; a thing's upper row, from its left end */
	FR_BLANK = 0x20, FR_BANK = 0x5b, FR_EARTH = 0x5c,
	FR_LOG_LEFT = 0x57, FR_LOG = 0x55, FR_LOG_RIGHT = 0x59,
	FR_TURTLE = 0x53, FR_TURTLE_2 = 0x51,
	FR_TRUCK = 0x4f, FR_TRUCK_2 = 0x4d,       /* the second one twice */
	FR_RACER = 0x47, FR_RACER_2 = 0x45,
	FR_CAR = 0x43, FR_CAR_2 = 0x41,
	FR_DIGGER = 0x4b, FR_DIGGER_2 = 0x49,
	FR_CROC = 0x95, FR_CROC_END = 0xa3,       /* the crocodile, from level 2: eight characters, every other code */
	/* the sprites: 0 the frog, 1 a second frog on a log and 2 the snake (from level 3), 3 to 7 what sits in the five
	   bays; and their pictures */
	FR_FROG = 0, FR_FRIEND = 1, FR_SNAKE = 2, FR_BAY = 3, FR_BAYS = 5,
	FR_UP = 0x39, FR_DOWN = 0x3a, FR_RIGHT = 0x3b, FR_LEFT = 0x3c, FR_SNAKE_A = 0x3d, FR_SKULL = 0x3f,
	FR_HOME = 0x38, FR_JAWS = 0x15, FR_JAWS_END = 0x17, FR_FLY = 0x19, FR_200 = 0x1a,   /* the jaws: $17 only their tip */
	FR_START_Y = 234, FR_START_ROW = 23, FR_MEDIAN_ROW = 13,
};

/* The playfield is on the screen, whole: its text, the bank, the median and the start */
static inline bool frogger_in_play(const uint8_t *mem)
{
	static const uint8_t text[] = {0x13, 0x03, 0x0f, 0x12, 0x05, 0x3a};   /* SCORE: */
	const uint8_t *s = mem + FR_SCREEN;

	for (int i = 0; i < 6; i++) if (s[i] != text[i]) return false;
	for (int x = 0; x < 40; x++) {
		if (s[40 + x] != FR_BANK || s[40 * FR_START_ROW + x] != FR_EARTH || s[40 * (FR_START_ROW + 1) + x] != FR_EARTH) return false;
	}
	return s[40 * FR_MEDIAN_ROW] == FR_EARTH && s[36] >= '0' && s[36] <= '9';
}
