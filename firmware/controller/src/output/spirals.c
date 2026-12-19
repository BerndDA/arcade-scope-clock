/* A spiral of quarter ellipses on the scope, see spirals.h. */
#include "spirals.h"

#include <stdio.h>

#define SHIFT_MAX 16
#define TURNS_MIN 2
#define TURNS_MAX 30

static int shift, turns = 10;
static float t;   /* the spiral's time, seconds */

void spirals_draw(struct scope_dl *dl)
{
	t += 0.02f;   /* the main loop's 50 Hz */
	scope_scene_spiral(dl, t, turns);
}

int spirals_quarter_shift(void) { return shift; }

bool spirals_arrow(int c)
{
	if (c == 'C' && shift < SHIFT_MAX) shift++;
	else if (c == 'D' && shift > -SHIFT_MAX) shift--;
	else if (c == 'A' && turns < TURNS_MAX) turns++;
	else if (c == 'B' && turns > TURNS_MIN) turns--;
	else return false;
	return c == 'C' || c == 'D';
}

void spirals_print(const struct stream_cfg *cfg)
{
	int step[4];
	unsigned x_axes;

	stream_spiral_ldac(cfg, step, &x_axes);
	printf("spiral: %d turns, loads shifted %+d steps (%+d.%d us): at steps %d %d %d %d (%s first)\n", turns, shift, shift / 2,
	       (shift < 0 ? -shift : shift) % 2 * 5, step[0], step[1], step[2], step[3], x_axes & 1 ? "X" : "Y");
}
