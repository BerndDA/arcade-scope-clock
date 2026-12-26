/*
 * The picture while a program is loaded into the flash: its name, a coin that turns, a bar that fills. The clock shows it
 * for a SNES game (../system/install.c), the boot loader for Doom and the way back (../../../boot/src/show.c).
 * Core 0 has no time for it and no code (the flash can't be read), so core 1 moves the coin and the bar in the
 * list itself, each time it begins it (beam_animate), from RAM. How far it really is comes only every quarter of a
 * second, a block at a time: the bar glides on to the next mark in the time a block took so far. Before the first
 * mark, while there is nothing to measure, a piece of the bar can go to and fro (loading_search).
 */
#pragma once

#include "scope.h"

/* What moves: its codes when it is whole. It is what a list begins with (loading_frame): the coins, then the bar's lines */
#define LOADING_BARS  5
#define LOADING_COINS 2
struct loading_moves { uint16_t bar_size, bar_left, bar_mid, coin_size[LOADING_COINS]; uint8_t bar_orbits; };
extern struct loading_moves loading_moves;

void loading_begin(void);
void loading_search(bool on);
/* done of `of` bytes are there, and the next mark is at `next`, expected in us after now */
void loading_mark(uint32_t done, uint32_t next, uint32_t of, uint32_t now, uint32_t us);
/* The parts of the picture, the frame first; loading_draw: all, in the clock */
void loading_frame(struct scope_dl *dl);
void loading_name(struct scope_dl *dl, const char *name);
void loading_text(struct scope_dl *dl, const char *text);
void loading_draw(struct scope_dl *dl, const char *name);
/* Core 1: a pass of the list begins at now (time_us_32()) */
void loading_tick(struct scope_dl *dl, uint32_t now);
