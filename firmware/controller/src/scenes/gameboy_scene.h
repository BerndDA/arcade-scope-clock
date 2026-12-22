/*
 * GAME BOY: an ordinary Game Boy emulator (../common/gameboy: Peanut-GB), its sound on the SID (gb2sid.h). Its 160 x 144 screen is
 * drawn as lines, as VIDEO's pictures are (vfill.h). One game is drawn as strokes instead, in ordinary lists:
 * Super Mario Land (../common/marioland). The cartridges are your own files: make
 * gameboy puts them into the flash (build/gameboy/).
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "pad.h"
#include "scope.h"

/* The cartridges in the flash (store.h: "gameboy/..."): how many, one's name, the chosen one */
int gameboy_cart_count(void);
const char *gameboy_cart_name_at(int i);
const char *gameboy_cart_name(void);
void gameboy_cart_set(int i);
void gameboy_cart_step(int dir);

/* Switch on with the chosen cartridge, and off. The machine is in the C64 emulator's RAM meanwhile */
void gameboy_enter(void);
void gameboy_leave(void);
/* Every pass of the main loop. paused: behind the menu; the display lists have their memory back then */
void gameboy_update(bool paused, struct pad_state pad);
/* The picture is on: nobody else may draw a list (its memory is the picture's), and the main loop calls
 * gameboy_poll() often: it runs a frame when its time has come. True: gameboy_strokes_draw() a list now */
bool gameboy_playing(void);
bool gameboy_poll(void);
void gameboy_strokes_draw(struct scope_dl *dl);
/* Super Mario Land: as strokes, or its screen as every other game's; not stored */
void gameboy_set_strokes(bool on);
/* No picture: why not */
void gameboy_draw(struct scope_dl *dl);
/* A key of the console while it plays: arrow 'A' up .. 'D' left, or a character. False: not one of ours */
bool gameboy_key(int c, bool arrow);
/* The beam ahead of its steps, in degrees of the orbit, as play.js's --phase; not stored */
float gameboy_phase(void);
void gameboy_set_phase(float deg);
/* Since the last call, for the log */
const char *gameboy_stats(void);
