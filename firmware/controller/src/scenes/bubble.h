/*
 * BUBBLE BOBBLE: level 1 of the C64 game on the shared C64 emulator (firmware/common/bubble), its picture the
 * clock's own strokes and circles, its sound on the SID board. The game isn't here: make bubble puts the state of a
 * C64 at the start of level 1 into the flash, from your own disk image.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "game.h"
#include "pad.h"
#include "scope.h"

/* Where make bubble puts it: the 68 KB below GIANA SISTERS. So the firmware must end below it (make build checks) */
#define BUBBLE_OFFSET (0x18F000u)

bool bubble_there(void);
/* Level 1, with its music. attract: silent, it plays itself until A or B. The emulator's RAM is the game's until
   bubble_leave() */
void bubble_enter(bool attract);
void bubble_leave(void);
/* Every frame. paused: behind the menu, silent. in: the keys; the pad's A or up jumps, B blows a bubble */
void bubble_update(bool paused, struct scope_input in, struct pad_state pad);
void bubble_draw(struct scope_dl *dl);
/* tunes.c's sid_out(): true if the write was the game's */
bool bubble_sid(uint8_t reg, uint8_t val, uint32_t cycle);
/* Since the last call, for the log */
const char *bubble_stats(void);
