/*
 * Drawn by hand over the game's pictures, for wolflines.cpp (things) and wolfscreen.cpp (title, menus, a level's end):
 * polylines, x and y in the picture's pixels, y down; -1 ends one, -2 the drawing. GPL-2.0, as Intenseflow.
 */
#pragma once

#include <stdint.h>

/* A thing's drawing (SPR_...), a second one with k = 1; NULL: none */
const int16_t *wolfart_thing(int shape, int k);
/* A picture's (C_BABYMODEPIC, ...); NULL: none */
const int16_t *wolfart_picture(int chunk, int k);
/* The next line of a drawing, x1 y1 x2 y2; i from 0. false: the end */
bool wolfart_line(const int16_t *a, int *i, float l[4]);
