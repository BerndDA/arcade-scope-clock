/* See figures.h. The drawings themselves stay where they are: ember.c, smkdrivers.c, smwhero.c */
#include "figures.h"

#include <math.h>

#include "ember.h"
#include "smkdrivers.h"
#include "smwdraw.h"
#include "smwhero.h"

/* ---- the hero draws with smwdraw.h's lines, which end here: pixels, y down, around his feet */
static struct {
	struct scope_dl *dl;
	float x, y, u;
} pen;
void smw_line(float x1, float y1, float x2, float y2, int part)
{
	(void)part;
	scope_line(pen.dl, pen.x + x1 * pen.u, pen.y - y1 * pen.u, pen.x + x2 * pen.u, pen.y - y2 * pen.u);
}
void smw_arc(float x, float y, float rx, float ry, uint8_t mask, int part)
{
	(void)part;
	scope_ellipse(pen.dl, pen.x + x * pen.u, pen.y - y * pen.u, rx * pen.u, ry * pen.u, mask);
}
void smw_hide(float x0, float y0, float x1, float y1) { (void)x0; (void)y0; (void)x1; (void)y1; }

void fig_hero(struct scope_dl *dl, float x, float y, float unit, bool right, int pose)
{
	pen.dl = dl;
	pen.x = x;
	pen.y = y;
	pen.u = unit;
	smw_hero(pose, 0.0f, 0.0f, right, true, false);
}

/* ---- smkdrivers.h's strokes */
static void strokes(struct scope_dl *dl, const int8_t *q, float x, float y, float u, bool right)
{
	const float f = right ? u : -u;

	while (*q) {
		const int8_t op = *q++;
		if (op == SMK_D) continue;
		if (op == SMK_P) {
			const int n = *q++;
			for (int j = 1; j < n; j++)
				scope_line(dl, x + f * (float)q[2 * j - 2], y + u * (float)q[2 * j - 1], x + f * (float)q[2 * j], y + u * (float)q[2 * j + 1]);
			q += 2 * n;
		} else {
			uint8_t m = (uint8_t)q[4];
			if (!right) {   /* mirrored: eighth k becomes 3 - k */
				uint8_t t = 0;
				for (int j = 0; j < 8; j++) if (m >> j & 1) t |= (uint8_t)(1u << ((11 - j) & 7));
				m = t;
			}
			scope_ellipse(dl, x + f * (float)q[0], y + u * (float)q[1], u * (float)q[2], u * (float)q[3], m);
			q += 5;
		}
	}
}

void fig_kart(struct scope_dl *dl, float x, float y, float unit, bool right, int driver, float wheels)
{
	static const int8_t body[] = {SMK_P, 9, -13,20, -32,22, -33,10, -28,7,  -28,7, -10,7, 14,7, 36,9, 20,19, SMK_P, 2, 20,19, 12,20, 0};
	const float f = right ? unit : -unit;

	strokes(dl, body, x, y, unit, right);
	for (int i = -1; i <= 1; i += 2) {
		const float wx = x + f * (i < 0 ? -21.0f : 23.0f), wy = y + 7.0f * unit;
		scope_circle(dl, wx, wy, 7.0f * unit, 0xFF);
		scope_line(dl, wx - 4.0f * unit * cosf(wheels), wy - 4.0f * unit * sinf(wheels), wx + 4.0f * unit * cosf(wheels), wy + 4.0f * unit * sinf(wheels));
	}
	strokes(dl, smk_drivers[driver & 7].view[SMK_SIDE], x, y, unit, right);
}

void fig_item(struct scope_dl *dl, float x, float y, float unit, bool right, int item) { strokes(dl, smk_items[item], x, y, unit, right); }

void fig_ember(struct scope_dl *dl, float x, float y, float unit, bool right, bool blows, float walk)
{
	const unsigned step = (unsigned)walk & 3;
	const unsigned pose = blows ? 8u + (right ? 0u : 2u) + (step & 1) : step + (right ? 0u : 4u);
	ember_draw(dl, x - 12.0f * unit, y + 20.2f * unit, unit, pose);
}

void fig_kiwi(struct scope_dl *dl, float x, float y, float r, float turn)
{
	scope_circle(dl, x, y, r, 0xFF);
	scope_circle(dl, x, y, 0.92f * r, 0xFF);
	scope_circle(dl, x, y, 0.27f * r, 0xFF);
	for (int i = 0; i < 11; i++) {
		const float a = turn + (float)i * SCOPE_TAU / 11.0f, c = cosf(a), s = sinf(a), in = i & 1 ? 0.42f : 0.46f;
		scope_line(dl, x + c * in * r, y + s * in * r, x + c * (in + 0.17f) * r, y + s * (in + 0.17f) * r);
	}
}

void fig_rock(struct scope_dl *dl, float x, float y, float r, float turn, float look)
{
	scope_circle(dl, x, y, r, 0xFF);
	for (int k = 0; k < 5; k++) {
		const float a = turn + (float)k * SCOPE_TAU / 5.0f;
		scope_line(dl, x + cosf(a) * r, y + sinf(a) * r, x + cosf(a) * 1.7f * r, y + sinf(a) * 1.7f * r);
	}
	scope_circle(dl, x + look * 0.35f * r, y + 0.2f * r, 0.24f * r, 0xFF);
}
