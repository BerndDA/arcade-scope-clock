/*
 * The circle generator's calibration, see calib.h.
 */
#include "calib.h"

#include <stdio.h>
#include <stdlib.h>

#include "settings.h"
#include "spirals.h"

#define PHASE_DEFAULT (STREAM_STEPS * 3 / 4)   /* main.c's: octant 0 three quarters into the squares */
#define SETTLE_DEFAULT 4   /* 2 us */
#define SETTLE_MAX 8

enum { SIZE, YX, PHASE, SETTLE, N_VALUES };
static int sel;   /* the value left/right change */

static int settle(void)
{
	int s = SETTLE_DEFAULT + settings.cal_settle;
	return s < 0 ? 0 : s > SETTLE_MAX ? SETTLE_MAX : s;
}

static int phase(void) { return ((PHASE_DEFAULT + settings.cal_phase) % STREAM_STEPS + STREAM_STEPS) % STREAM_STEPS; }

void calib_cfg(struct stream_cfg *cfg)
{
	/* Y against X; the larger of the two stays at full size, so no code runs past 65535 */
	float k = 1.0f + (float)settings.cal_yx / 1000.0f;

	cfg->blank_phase = phase();
	cfg->settle = settle();
	cfg->cos_x = k > 1.0f ? (uint16_t)(32768.0f / k + 0.5f) : 32768;
	cfg->cos_y = k < 1.0f ? (uint16_t)(32768.0f * k + 0.5f) : 32768;
	/* SIZE: shapes smaller below 0, the positions closer to the middle above
	 * (the picture smaller, nothing past full scale) */
	float s = 1.0f + (float)settings.cal_size / 1000.0f;
	cfg->size = s < 1.0f ? (uint32_t)(65536.0f * s + 0.5f) : 65536;
	cfg->pos = s > 1.0f ? (uint32_t)(65536.0f / s + 0.5f) : 65536;
	cfg->quarter_shift = spirals_quarter_shift();   /* @spiral's, not stored yet */
}

/* "+1.2" from tenths */
static void tenths(char s[8], int v)
{
	snprintf(s, 8, "%c%d.%d", v < 0 ? '-' : '+', abs(v) / 10, abs(v) % 10);
}

/* The four values as text */
static void values(char v[N_VALUES][16])
{
	char sz[8], yx[8];

	tenths(sz, settings.cal_size);
	tenths(yx, settings.cal_yx);
	snprintf(v[SIZE], 16, "SIZE %s", sz);
	snprintf(v[YX], 16, "Y/X %s", yx);
	snprintf(v[PHASE], 16, "PHASE %d", phase());
	snprintf(v[SETTLE], 16, "SETTLE %d.%d", settle() / 2, settle() % 2 * 5);
}

void calib_print(void)
{
	char v[N_VALUES][16];

	values(v);
	printf("cal:");
	for (int i = 0; i < N_VALUES; i++) printf(i == sel ? " [%s]" : " %s", v[i]);
	printf("  (%%, %%, steps, us; up/down choose, left/right change)\n");
}

bool calib_arrow(int c)
{
	int dir = c == 'C' ? 1 : c == 'D' ? -1 : 0;

	if (c == 'A' || c == 'B') {
		sel = (sel + (c == 'A' ? N_VALUES - 1 : 1)) % N_VALUES;
		calib_print();
		return false;   /* nothing to store */
	}
	if (!dir) return false;
	switch (sel) {
	case SIZE:
		if (abs(settings.cal_size + dir) > CAL_MAX) return false;
		settings.cal_size = (int16_t)(settings.cal_size + dir);
		break;
	case YX:
		if (abs(settings.cal_yx + dir) > CAL_MAX) return false;
		settings.cal_yx = (int16_t)(settings.cal_yx + dir);
		break;
	case PHASE:
		settings.cal_phase = (int8_t)((settings.cal_phase + dir + 32 + STREAM_STEPS) % STREAM_STEPS - 32);
		break;
	default:
		if (settle() + dir < 0 || settle() + dir > SETTLE_MAX) return false;
		settings.cal_settle = (int8_t)(settle() + dir - SETTLE_DEFAULT);
		break;
	}
	calib_print();
	return true;
}

/*
 * The picture, for the scope's ±1:
 * - a square of lines: SIZE until its corners meet. A line's centre comes
 *   from the position DAC (exact, from the reference), its length from the
 *   sine's amplitude (the filter's gain, which trimming changes): too short,
 *   the sides stop before the corners; too long, they cross.
 * - a circle in it: Y/X until it touches all four sides. The lines are sine
 *   on both axes, so only the circle's Y (the cosine) can differ. The scope's
 *   own X and Y gains change both alike.
 * - a cross of lines at ±45 degrees (sine and -sine on Y): thin lines when
 *   the filters, the inverter and the scope's channels are in phase; a
 *   phase error opens them into flat ellipses (RV1, RV2).
 * - two arcs, octants 0 and 4, on a larger circle, with ticks where each
 *   should start and end: PHASE until they fit.
 * - a row of small circles at the top, each drawn once: the settle time
 *   darkens the start of each (a gap clockwise from about 12 o'clock).
 *   SETTLE as short as it gets without a streak between the circles.
 * - the values, at the bottom, the chosen one between arrowheads.
 */
void calib_draw(struct scope_dl *dl)
{
	const float r = 0.66f, d = r * 0.7071f, ra = 0.84f;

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

	/* Small circles, each once (path below SCOPE_LREF): the settle time shows on each */
	for (int i = 0; i < 7; i++) scope_circle(dl, -0.45f + 0.15f * (float)i, 0.86f, 0.045f, 0xFF);

	/* The values in two columns, the chosen one between arrowheads (as in the menu) */
	char v[N_VALUES][16];
	const float h = 0.055f;
	values(v);
	for (int i = 0; i < N_VALUES; i++) {
		float x = i % 2 ? 0.4f : -0.4f, y = i < 2 ? -0.80f : -0.92f;
		scope_text(dl, v[i], x, y, h);
		if (i != sel) continue;
		float w = scope_text_width(v[i], h) / 2 + 0.06f, c = h * 0.45f;
		scope_line(dl, x - w + c, y + h / 2, x - w, y);
		scope_line(dl, x - w, y, x - w + c, y - h / 2);
		scope_line(dl, x + w - c, y + h / 2, x + w, y);
		scope_line(dl, x + w, y, x + w - c, y - h / 2);
	}
}
