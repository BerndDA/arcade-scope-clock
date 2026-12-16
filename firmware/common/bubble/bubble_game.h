/*
 * BUBBLE BOBBLE, level 1: the C64 game on the shared C64 emulator (../c64, C64_GAME), played on from the state
 * bubble_boot() took. Its picture is the clock's own: where the game has its platforms, figures and bubbles there
 * are planks, Fizz, the Jellies and circles, all our own. What the controller and the simulator share. No game data here.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "c64.h"
#include "scope.h"

/* From a state (the 64 KB of RAM behind it): the start of level 1. It must stay where it is: the level starts over
   from it. false: it isn't a state */
bool bubble_game_start(const struct c64_state *st);
/* 20 ms with these buttons; jump also jumps on bubbles, fire blows one. When the level is done, or the last life
   lost, a card shows for a few seconds and level 1 starts again. false: the C64 has stopped */
bool bubble_game_play(bool left, bool right, bool jump, bool fire);
/* The same with its own player; random: any 32 bits */
bool bubble_game_demo(uint32_t random);
/* The demo has shown enough: start it anew */
bool bubble_game_demo_over(void);
/* Nobody plays: a minute without a button. Then the demo */
bool bubble_game_idle(void);
/* For the tests and the log: level 1 done and games over since the start; monsters left */
int bubble_game_cleared(void);
int bubble_game_lost(void);
int bubble_game_monsters(void);
/* press: what starts a game, "PRESS A" (shown in the demo) */
void bubble_game_draw(struct scope_dl *dl, bool demo, const char *press);
