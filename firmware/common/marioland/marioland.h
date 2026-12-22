/*
 * Super Mario Land (Game Boy) drawn by the clock: the game runs on the emulator (../gameboy), its picture is made
 * anew from the tile map and the sprites' list, as strokes and ellipses. The ROM is your own file, nothing of it is
 * here. Plain C, float only.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "gameboy.h"
#include "scope.h"

bool marioland_is(const uint8_t *rom, uint32_t size);
/* mem (8-byte aligned, marioland_size() bytes) is its own until the end */
size_t marioland_size(void);
void marioland_start(void *mem);
/* Before each gameboy_frame(): notes the scroll that frame is shown with */
void marioland_before(void);
void marioland_draw(struct scope_dl *dl);
