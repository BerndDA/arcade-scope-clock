/*
 * "@letters": a test page for the letters' brightness. A stroke shorter than
 * one orbit (32 us) still gets a whole one, so short strokes (dots, serifs,
 * the strokes of small text) come out brighter than long ones. With
 * scope_dl.thin they are shown on one pass of the list in up to thin
 * instead (stream.c). The page shows the same text twice: left without
 * thin, right with it, at four sizes; the list can be padded with dark
 * orbits so the passes come slower, to judge the flicker on real phosphor.
 * Here the list isn't limited (scope_dl_thin_limit), so the flicker shows.
 * On the HM 412 (2026-12-18): good up to thin 4 and lists of 312 orbits,
 * now SCOPE_TEXT_THIN and SCOPE_THIN_MAX_ORBITS for all text.
 *   left/right: thin off, 2, 3, 4, 6, 8 (the right column)
 *   up/down: the list's length: as drawn, or padded to 200, 312, 416, 625 orbits
 */
#pragma once

#include <stdbool.h>

#include "scope.h"

void letters_draw(struct scope_dl *dl);
/* An arrow key ('A' up .. 'D' left); true if something changed */
bool letters_arrow(int c);
/* The settings, on the console */
void letters_print(void);
