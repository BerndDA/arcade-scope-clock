// firmware/common/scope draws for the clock's circle generator: every shape is
// an orbit (an ellipse with an octant mask, or a line). This turns those orbits
// into strokes of the DisplayList here, so the games, the clock faces and the
// font are the same code as on the clock and in the simulator.
#pragma once
#include "draw.h"
extern "C" {
#include "scope.h"
#include "game.h"
}

// The one list the common code draws into (from the heap: SCOPE_DL_MAX shapes)
struct scope_dl *scopeList();
// The shapes from item first on, as strokes
void drawOrbits(DisplayList &d, const struct scope_dl &s, int first = 0);
