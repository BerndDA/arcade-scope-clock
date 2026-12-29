/*
 * The eight rooms of Jack in the Dark drawn by hand, as lines and ellipses over the game's pictures, for jackroom.cpp
 * instead of what jacktrace.cpp finds in them. GPL-2.0-or-later.
 */
#pragma once

#include <stdint.h>

#include <vector>

#include "jackroom.h"


/* The drawing for a picture (320 x 200 indices), NULL: none. Small changes in the picture (its animations) do not matter */
const std::vector<jack_mark> *jackart(const uint8_t *picture);
/* Which of the eight it is, as the game counts them, -1: none */
int jackart_camera(const uint8_t *picture);
/* A picture's marks by which it is known: for the table in jackart.cpp */
#define JACKART_ROWS 8
void jackart_rows(const uint8_t *picture, uint32_t *rows);
