/*
 * The circle generator's calibration, see calib.h.
 */
#include "calib.h"

#include <stdio.h>
#include <stdlib.h>

#include "settings.h"

#define PHASE_DEFAULT (STREAM_STEPS * 3 / 4)   /* main.c's: octant 0 three quarters into the squares */

static int phase(void) { return ((PHASE_DEFAULT + settings.cal_phase) % STREAM_STEPS + STREAM_STEPS) % STREAM_STEPS; }

void calib_cfg(struct stream_cfg *cfg)
{
	/* Y against X; the larger of the two stays at full size, so no code runs past 65535 */
	float k = 1.0f + (float)settings.cal_yx / 1000.0f;

	cfg->blank_phase = phase();
	cfg->cos_x = k > 1.0f ? (uint16_t)(32768.0f / k + 0.5f) : 32768;
	cfg->cos_y = k < 1.0f ? (uint16_t)(32768.0f * k + 0.5f) : 32768;
}

/* "+1.2" from tenths */
static void tenths(char *s, int v)
{
	sprintf(s, "%c%d.%d", v < 0 ? '-' : '+', abs(v) / 10, abs(v) % 10);
}

void calib_print(void)
{
	char yx[12];

	tenths(yx, settings.cal_yx);
	printf("cal: Y/X %s %%, blank_phase %d (default %d); arrows up/down Y/X, left/right the phase\n", yx, phase(),
	       PHASE_DEFAULT);
}

bool calib_arrow(int c)
{
	if (c == 'A' && settings.cal_yx < CAL_YX_MAX) settings.cal_yx++;
	else if (c == 'B' && settings.cal_yx > -CAL_YX_MAX) settings.cal_yx--;
	else if (c == 'C') settings.cal_phase = (int8_t)((settings.cal_phase + 1 + 32) % STREAM_STEPS - 32);
	else if (c == 'D') settings.cal_phase = (int8_t)((settings.cal_phase - 1 + 32 + STREAM_STEPS) % STREAM_STEPS - 32);
	else return false;
	calib_print();
	return true;
}

/*
 * The picture, for the scope's ±1:
 * - a circle in a square of lines touching it: the lines are sine on both
 *   axes, so only the circle's Y/X can differ. Up or down until it touches
 *   all four sides (the scope's own X and Y gains change both alike).
 * - a cross of lines at ±45 degrees (sine and -sine on Y): thin lines when
 *   the filters, the inverter and the scope's channels are in phase; a
 *   phase error opens them into flat ellipses (RV1, RV2).
 * - two arcs, octants 0 and 4, on a larger circle, with ticks where each
 *   should start and end: left/right until they fit.
 * - the values, at the bottom.
 */
void calib_draw(struct scope_dl *dl)
{
	const float r = 0.7f, d = r * 0.7071f, ra = 0.86f;

	scope_line(dl, -r, -r, r, -r);
	scope_line(dl, r, -r, r, r);
	scope_line(dl, r, r, -r, r);
	scope_line(dl, -r, r, -r, -r);
	scope_circle(dl, 0.0f, 0.0f, r, 0xFF);
	scope_line(dl, -d, -d, d, d);
	scope_line(dl, -d, d, d, -d);

	/* Octant 0 runs clockwise from the leftmost point (180 degrees) to 135; octant 4 from 0 to -45 */
	scope_circle(dl, 0.0f, 0.0f, ra, 0x11);
	static const float tick[4][2] = {{-1.0f, 0.0f}, {-0.7071f, 0.7071f}, {1.0f, 0.0f}, {0.7071f, -0.7071f}};
	for (int i = 0; i < 4; i++)
		scope_line(dl, tick[i][0] * (ra - 0.05f), tick[i][1] * (ra - 0.05f), tick[i][0] * (ra + 0.05f), tick[i][1] * (ra + 0.05f));

	char s[40], yx[12];
	tenths(yx, settings.cal_yx);
	snprintf(s, sizeof s, "Y/X %s  PHASE %d", yx, phase());
	scope_text(dl, s, 0.0f, -0.88f, 0.07f);
}
