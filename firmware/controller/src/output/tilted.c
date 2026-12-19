/* Tilted ellipses on the scope, see tilted.h. */
#include "tilted.h"

#include <stdio.h>

static bool wait = true, turning = true;
static float t;                 /* the atom's time, seconds: stands while it doesn't turn */
static int pass_orbits, dark;   /* the last list's orbits, and its dark ones */

void tilted_draw(struct scope_dl *dl)
{
	if (turning) t += 0.02f;   /* the main loop's 50 Hz */
	dl->phase_nowait = !wait;
	int from = dl->n;
	scope_scene_tilt(dl, t);
	pass_orbits = 0;
	dark = 0;
	for (int i = from; i < dl->n; i++) {
		pass_orbits += dl->items[i].orbits;
		if (!dl->items[i].mask) dark += dl->items[i].orbits;
	}
}

bool tilted_arrow(int c)
{
	bool w = wait, r = turning;

	if (c == 'C') wait = true;
	else if (c == 'D') wait = false;
	else if (c == 'A') turning = true;
	else if (c == 'B') turning = false;
	if (w == wait && r == turning) return false;
	tilted_print();
	return true;
}

void tilted_print(void)
{
	printf("tilt: WAIT %s, %s", wait ? "on" : "off", turning ? "turning" : "standing");
	if (pass_orbits) printf("; %d orbits a pass, %d of them dark", pass_orbits, dark);   /* the last list's */
	printf("\n");
}
