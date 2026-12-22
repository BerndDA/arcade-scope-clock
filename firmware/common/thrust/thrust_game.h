/*
 * THRUST as it is: the C64 game on the shared C64 emulator, a frame at a time. This version is played on the keyboard
 * only, so the pad's buttons press its keys. Its picture is its own C64 screen (../c64/c64pic.h), not redrawn.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "c64.h"

struct thrust_keys {
	bool left, right;    /* A, S: turn */
	bool thrust;         /* SHIFT */
	bool fire;           /* RETURN */
	bool shield;         /* space: the shield, and the beam that takes fuel and the pod */
	bool start;          /* space, at the title only */
};

/* The title, from a state with its RAM behind it (thrust_boot.h). line: c64_on_line()'s, for the picture; NULL: none */
bool thrust_game_start(const struct c64_state *st, void (*line)(int line));
/* A 50th of a second; false: the C64 stopped */
bool thrust_game_frame(struct thrust_keys k);
bool thrust_game_title(void);          /* it plays by itself and waits for space */
const uint8_t *thrust_game_ram(void);
