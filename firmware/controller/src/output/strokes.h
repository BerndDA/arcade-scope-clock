/*
 * "@strokes": a test page for lines lit only where the beam runs fastest
 * (scope_dl_window, scope.h). Three columns, the same text and strokes:
 *   OFF     every stroke a whole orbit, every pass (short ones bright)
 *   THIN    as the clock draws text now: short strokes on one pass in up to 4
 *   WINDOW  the lines swung wider and lit only near their middle, on w steps
 *           each side, times as many orbits as keep the beam time per length;
 *           the arcs thinned as in THIN; all of it times text_bright, as a
 *           WINDOW build draws text
 * Each column's orbits per pass at its foot. The list isn't limited
 * (scope_dl_thin_limit), so THIN's flicker shows as on @letters.
 *   left/right: the window's steps w (1 to 16; 16 is the whole sweep)
 *   up/down: WINDOW's brightness, x1 to x3 (text_bright)
 * The list padded to 312 orbits (100 Hz passes), as judged on the HM 412.
 */
#pragma once

#include <stdbool.h>

#include "scope.h"

void strokes_draw(struct scope_dl *dl);
/* An arrow key ('A' up .. 'D' left); true if something changed */
bool strokes_arrow(int c);
/* The settings, on the console */
void strokes_print(void);
