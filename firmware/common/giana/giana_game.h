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

/* From a state (the 64 KB of RAM behind it, as make giana puts them into the flash): the title. go: straight on
   to stage 1, as if fire had been pressed there. false: it isn't a state */
bool giana_game_start(const struct c64_state *st, bool go);
/* 20 ms with the joystick so (C64_LEFT ...); false: the C64 has stopped */
bool giana_game_frame(uint8_t joystick);
/* In a stage: the status line shows lives */
bool giana_game_stage(void);
/* The title, which rolls by */
bool giana_game_title(void);
/* The demo is over: a minute of it, or all its lives. Then giana_game_start() */
bool giana_game_demo_over(void);
/* Nobody plays: a minute without a button, or the title's song has played twice. Then the demo */
bool giana_game_idle(void);
/* left, right, down; jump and fire in a stage. At the title jump starts a game, fire alone one for two: Giana and
   her sister Maria take turns, a life each. A high score gets the name CLOCK */
bool giana_game_play(bool left, bool right, bool down, bool jump, bool fire);
/* The demo: the title once, then the game with its own player, to the right. A frame of it; random: any 32 bits */
bool giana_game_demo(uint32_t random);
bool giana_game_over(void);     /* the high scores: a player's last life is gone. A button goes on */
bool giana_game_two(void);      /* a game for two */
bool giana_game_maria(void);    /* the last stage was Maria's */
int giana_game_shapes(void);    /* in this frame's picture, a stage's or the title's; -1: neither */
/* The buttons that start a game for one and for two: "A", "B" */
void giana_game_draw(struct scope_dl *dl, bool demo, const char *one, const char *both);
