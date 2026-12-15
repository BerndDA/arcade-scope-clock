/*
 * GIANA SISTERS: the C64 game on the shared C64 emulator (../c64, C64_GAME), its screen as lines and
 * circles (VICE's video/scopegame.c, in the submodule). What the controller and the simulator share:
 * a frame of the game, the player of its demo, the picture. No game data here.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "c64.h"
#include "scope.h"

/* From a state (the 64 KB of RAM behind it, as make giana puts them into the flash): stage 1, three lives.
   false: it isn't one */
bool giana_game_start(const struct c64_state *st);
/* 20 ms with the joystick so (C64_LEFT ...); false: the C64 has stopped */
bool giana_game_frame(uint8_t joystick);
/* In a stage: the status line shows lives */
bool giana_game_stage(void);
/* Not in a stage for longer than one takes to come: the title, or the list of high scores */
bool giana_game_waits(void);
/* left, right, down; jump and fire in a stage, either starts a game. A high score gets the name CLOCK */
bool giana_game_play(bool left, bool right, bool down, bool jump, bool fire);
/* The demo: a frame with its own player, to the right. random: any 32 bits */
bool giana_game_demo(uint32_t random);
int giana_game_shapes(void);    /* in this frame's picture; -1: not in a stage */
/* press: what starts a game, "PRESS A" */
void giana_game_draw(struct scope_dl *dl, bool demo, const char *press);
