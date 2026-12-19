/*
 * Tilted ellipses: an atom whose three orbits turn slowly, see scope.h
 * (scope_ellipse_tilted). Each orbit has its own phase of the cosine square
 * wave; the upright shapes (nucleus, electrons) come first, so the phase
 * changes four times a pass and the filter settles in dark orbits.
 */
#include "scope.h"

#include <math.h>

#define ORBIT_A 0.86f   /* half axes of the three orbits */
#define ORBIT_B 0.30f

void scope_scene_tilt(struct scope_dl *dl, float t)
{
	const float turn = 0.12f * t;   /* the whole atom, radians */

	/* Nucleus: six around one */
	scope_circle(dl, 0.0f, 0.0f, 0.055f, 0xFF);
	for (int k = 0; k < 6; k++) {
		float a = (float)k * SCOPE_TAU / 6.0f + 0.4f * t;
		scope_circle(dl, 0.075f * cosf(a), 0.075f * sinf(a), 0.045f, 0xFF);
	}

	/* An electron on each orbit, running clockwise as the beam does */
	for (int k = 0; k < 3; k++) {
		float ang = turn + (float)k * SCOPE_TAU / 6.0f;
		float s = 1.7f * t + (float)k * 2.1f;
		float c = cosf(ang), sn = sinf(ang);
		float u = ORBIT_A * cosf(s), v = -ORBIT_B * sinf(s);
		float x = u * c - v * sn, y = u * sn + v * c;
		scope_circle(dl, x, y, 0.04f, 0xFF);
		scope_circle(dl, x, y, 0.018f, 0xFF);
	}

	/* The orbits, 60° apart */
	for (int k = 0; k < 3; k++) {
		scope_ellipse_tilted(dl, 0.0f, 0.0f, ORBIT_A, ORBIT_B, turn + (float)k * SCOPE_TAU / 6.0f, 0xFF);
	}
	scope_dl_settle(dl);
}
