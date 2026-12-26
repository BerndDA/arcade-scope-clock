/*
 * The picture while a game is loaded into the flash (../system/install.c): its name, a coin that turns, a bar that fills.
 * Core 0 has no time for it and no code (the flash can't be read), so core 1 moves the coin and the bar in the
 * list itself, each time it begins it (beam_animate), from RAM. How far it really is comes only every quarter of a
 * second, a block at a time: the bar glides on to the next mark in the time a block took so far.
 */
#pragma once

#include "scope.h"

void loading_begin(void);
/* done of `of` bytes are there, and the next mark is at `next`, expected in us after now */
void loading_mark(uint32_t done, uint32_t next, uint32_t of, uint32_t now, uint32_t us);
void loading_draw(struct scope_dl *dl, const char *name);
/* Core 1: a pass of the list begins at now (time_us_32()) */
void loading_tick(struct scope_dl *dl, uint32_t now);
