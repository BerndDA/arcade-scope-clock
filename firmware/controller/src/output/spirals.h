/*
 * "@spiral": a spiral of quarter ellipses on the scope (scope_spiral, scope.h;
 * the turning one of common/scope/spiral.c). Each orbit loads the DACs at its
 * four zero crossings (stream.h); if a load comes early or late, the beam
 * jumps there: little steps in the spiral at the top, right, bottom and left.
 *   left/right: the loads earlier / later, in steps of 0.5 us
 *     (stream_cfg.quarter_shift; not stored: 0, the default, was best on the HM 412)
 *   up/down: more / fewer turns
 */
#pragma once

#include <stdbool.h>

#include "scope.h"
#include "stream.h"

void spirals_draw(struct scope_dl *dl);
/* An arrow key ('A' up .. 'D' left); true if the loads moved (the stream's cfg to set again) */
bool spirals_arrow(int c);
/* The settings, on the console; cfg: the stream's, for the loads' steps */
void spirals_print(const struct stream_cfg *cfg);
/* The loads' shift, for calib_cfg */
int spirals_quarter_shift(void);
