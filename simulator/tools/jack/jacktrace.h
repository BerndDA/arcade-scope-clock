/*
 * A room's picture as lines, for jacklines.cpp: edges found in its pixels (it is dithered, so smoothed first), thinned,
 * the ones that matter most first. Done once for each camera, on the Mac; for the Pico it can be done beforehand.
 * No engine in here. GPL-2.0-or-later.
 */
#pragma once

#include <stdint.h>

#include <vector>

struct jack_stroke { float x1, y1, x2, y2; };   /* the game's pixels */
struct jack_chain { float weight; std::vector<jack_stroke> s; };

/* picture: 320 x 200 indices; pal: R G B, 256 times; masks: one bit for each thing something can be hidden by, its
   outline counts more */
std::vector<jack_chain> jacktrace(const uint8_t *picture, const uint8_t *pal, const uint32_t *masks);

/* Points a to b of a polyline: keep[] marks those needed to stay within tol of it */
void jacktrace_thin(const float (*p)[2], uint8_t *keep, int a, int b, float tol);
