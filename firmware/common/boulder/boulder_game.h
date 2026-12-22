/*
 * BOULDER DASH: the C64 game (First Star Software, 1984, by Peter Liepa with Chris Gray) on the shared C64 emulator
 * (../c64, C64_GAME), played on from the state boulder_boot() took at its title. The original runs; its picture is the
 * clock's own, from the cave in its memory: tunnels as outlines, boulders as circles, everything that moves gliding
 * from tile to tile. No game data here.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "c64.h"
#include "scope.h"

/* From a state (the 64 KB of RAM behind it): the title. false: it isn't a state */
bool boulder_game_start(const struct c64_state *st);
/* 20 ms with these buttons. At the title left/right choose the cave, up/down the level, grab starts. In a cave grab
   with a direction digs or pushes without a step; give_up: lose this life (when stuck). false: the C64 has stopped */
bool boulder_game_play(bool left, bool right, bool up, bool down, bool grab, bool give_up);
/* The next of three zooms, 0 the widest: 17, 12 or 9 tiles across; returns it */
int boulder_game_zoom(void);
/* The same without a hand: the game shows its title and its own demo; the view keeps Rockford in the middle and changes
   its zoom by itself (the player's stays as it was) */
bool boulder_game_demo(void);
/* Nobody plays: a minute without a button. Then the demo, from the start */
bool boulder_game_idle(void);
/* The demo has shown enough: start it anew */
bool boulder_game_demo_over(void);
/* The C64's memory, for the tests */
uint8_t *boulder_game_ram(void);
/* press: what starts a game, "PRESS A" */
void boulder_game_draw(struct scope_dl *dl, bool demo, const char *press);
