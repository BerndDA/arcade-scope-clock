/*
 * "@tilt": tilted ellipses on the scope (scope_ellipse_tilted, scope.h): the
 * atom of common/scope/tilt.c, its three orbits each on its own phase of the
 * cosine square wave.
 *   left/right: WAIT off / on. On, the list gives the cosine filter time to
 *     follow each change of phase (dark orbits); off, the phase changes with
 *     the shape itself, and the orbits start skewed while the filter catches up
 *   up/down: the atom turns / stands still
 * The console shows the orbits per pass and how many of them are dark.
 */
#pragma once

#include <stdbool.h>

#include "scope.h"

void tilted_draw(struct scope_dl *dl);
/* An arrow key ('A' up .. 'D' left); true if something changed */
bool tilted_arrow(int c);
/* The settings, on the console */
void tilted_print(void);
