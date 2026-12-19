/*
 * GIANA SISTERS: the C64 game itself on the shared C64 emulator (firmware/common/c64, C64_GAME), its
 * picture as lines and circles (VICE's video/scopegame.c, in the submodule), its sound on the SID board.
 * The game isn't here: make giana puts the state of a C64 that has loaded it into the flash, from your
 * own disk image.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "pad.h"
#include "game.h"
#include "scope.h"

/* Where make giana puts it: the 128 KB below the comics. So the firmware must end below it (make build checks) */
#define GIANA_OFFSET (0x1A0000u)

bool giana_there(void);
/* The title, with its music; A or B starts the game. attract: silent, and after the title it plays itself, until A or B. The emulator's RAM is the game's until giana_leave() */
void giana_enter(bool attract);
void giana_leave(void);
/* Every frame. paused: behind the menu, silent. in: the keys; the pad's A or up jumps, B fires */
void giana_update(bool paused, struct scope_input in, struct pad_state pad);
void giana_draw(struct scope_dl *dl);
/* tunes.c's sid_out(): true if the write was the game's */
bool giana_sid(uint8_t reg, uint8_t val, uint32_t cycle);
/* Since the last call, for the log */
const char *giana_stats(void);
