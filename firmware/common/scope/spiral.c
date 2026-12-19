/*
 * A spiral of quarter ellipses (scope_spiral), turning: its start runs
 * outward, so the arms seem to turn and flow out, as a hypnotist's disc.
 */
#include "scope.h"

#include <math.h>

#define R_OUT 0.92f   /* the outermost turn */

void scope_scene_spiral(struct scope_dl *dl, float t, int turns)
{
	if (turns < 1) {
		turns = 1;
	}
	const float pitch = R_OUT / ((float)turns + 1.0f);   /* the radius gained in one turn */
	float start = pitch * (0.6f * t - floorf(0.6f * t));     /* 0.6 turns a second */

	scope_spiral(dl, 0.0f, 0.0f, start, start + pitch * (float)turns, turns);
}
