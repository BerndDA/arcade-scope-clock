/*
 * BOULDER DASH: the C64 game on the shared C64 emulator (firmware/common/boulder), its picture the clock's own strokes
 * and circles, its sound on the SID board. The game isn't here: make boulder puts the state of a C64 at its title
 * into the flash, from your own disk image.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "game.h"
#include "pad.h"
#include "scope.h"

bool boulder_there(void);
/* The title, with its music. attract: silent, the game shows its demo until A or B. The emulator's RAM is the game's
   until boulder_leave() */
void boulder_enter(bool attract);
void boulder_leave(void);
/* Every frame. paused: behind the menu, silent. The d-pad digs, A grabs without a step, B for a second gives up a life,
   VOLUME zooms in, twice, and out again */
void boulder_update(bool paused, struct scope_input in, struct pad_state pad);
void boulder_draw(struct scope_dl *dl);
/* tunes.c's sid_out(): true if the write was the game's */
bool boulder_sid(uint8_t reg, uint8_t val, uint32_t cycle);
/* Since the last call, for the log */
const char *boulder_stats(void);
