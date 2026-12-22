/*
 * FROGGER: the C64 game on the shared C64 emulator (firmware/common/frogger), its picture the clock's own strokes and
 * circles, its sound on the SID board. Neither the game nor the C64's ROMs it needs are here: make frogger puts the
 * state of a C64 at the start of a game into the flash, from your own disk image and your VICE's ROMs.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "game.h"
#include "pad.h"
#include "scope.h"

bool frogger_there(void);
/* A game. attract: silent, it plays itself until A or B. The emulator's RAM is the game's until frogger_leave() */
void frogger_enter(bool attract);
void frogger_leave(void);
/* Every frame. paused: behind the menu, silent. A press is a hop; A and B hop up, too */
void frogger_update(bool paused, struct scope_input in, struct pad_state pad);
void frogger_draw(struct scope_dl *dl);
/* tunes.c's sid_out(): true if the write was the game's */
bool frogger_sid(uint8_t reg, uint8_t val, uint32_t cycle);
/* Since the last call, for the log */
const char *frogger_stats(void);
