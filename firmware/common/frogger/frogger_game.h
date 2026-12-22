/*
 * FROGGER: the C64 game (Interceptor Software, 1983) on the shared C64 emulator (../c64, C64_GAME, with the C64's
 * ROMs), played on from the state frogger_boot() took at the start of a game. The original runs; its picture is the
 * clock's own: logs, turtles, cars and the frog as strokes and circles, the lanes gliding where the game moves them
 * in steps of a character. No game data here.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "c64.h"
#include "scope.h"

/* From a state (RAM and ROMs behind it): the start of a game. It must stay where it is: the ROMs are read there, and
   the next game starts from it. false: it isn't a state */
bool frogger_game_start(const struct c64_state *st);
/* 20 ms with these buttons (a press is a hop). After the last life a card shows the score for a few seconds, then a
   new game starts. false: the C64 has stopped */
bool frogger_game_play(bool left, bool right, bool up, bool down);
/* The same with its own player; random: any 32 bits */
bool frogger_game_demo(uint32_t random);
/* The demo has shown enough: start it anew */
bool frogger_game_demo_over(void);
/* Nobody plays: a minute without a button. Then the demo */
bool frogger_game_idle(void);
/* For the tests and the log: games over and frogs brought home since the start */
int frogger_game_lost(void);
int frogger_game_homes(void);
const uint8_t *frogger_game_ram(void);
/* press: what starts a game, "PRESS A" (shown in the demo) */
void frogger_game_draw(struct scope_dl *dl, bool demo, const char *press);
