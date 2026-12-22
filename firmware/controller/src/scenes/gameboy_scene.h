/*
 * GAME BOY: an ordinary Game Boy emulator (../common/gameboy: Peanut-GB), its sound on the SID (gb2sid.h). Its 160 x 144 screen is
 * drawn as lines, as VIDEO's pictures are (vfill.h). One game is drawn as strokes instead, in ordinary lists:
 * Super Mario Land (../common/marioland). The cartridges are your own files: make
 * gameboy puts them into the flash (build/gameboy/).
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "mode.h"
#include "scope.h"

/* The cartridges in the flash (store.h: "gameboy/..."): how many, one's name, the chosen one */
int gameboy_cart_count(void);
const char *gameboy_cart_name_at(int i);
const char *gameboy_cart_name(void);
void gameboy_cart_set(int i);
void gameboy_cart_step(int dir);

/* With the chosen cartridge. Behind the menu the display lists have their memory back */
extern const struct mode gameboy_mode;
/* The picture is on: nobody else may draw a list (its memory is the picture's), and the main loop calls
 * gameboy_poll() often: it runs a frame when its time has come. True: gameboy_strokes_draw() a list now */
bool gameboy_playing(void);
bool gameboy_poll(void);
void gameboy_strokes_draw(struct scope_dl *dl);
/* Super Mario Land: as strokes, or its screen as every other game's; not stored */
void gameboy_set_strokes(bool on);
/* A key of the console while it plays: arrow 'A' up .. 'D' left, or a character. False: not one of ours */
bool gameboy_key(int c, bool arrow);
/* The beam ahead of its steps, in degrees of the orbit, as play.js's --phase; not stored */
float gameboy_phase(void);
void gameboy_set_phase(float deg);
