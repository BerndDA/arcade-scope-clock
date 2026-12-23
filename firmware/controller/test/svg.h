/* A display list as an SVG, for the previews */
#pragma once
#include <math.h>
#include <stdio.h>

#include "scope.h"

/* An orbit as the beam runs it: x = cx - ax cos t, y follows the mux; lit by octant */
static void svg_orbit(FILE *f, const struct scope_orbit *o, int px)
{
	float ax = (float)o->sx / 65535.0f * SCOPE_SIZE_FULL, ay = (float)o->sy / 65535.0f * SCOPE_SIZE_FULL;
	float cx = (float)o->px / 4095.0f * 2.0f - 1.0f, cy = (float)SCOPE_POS(o->py) / 4095.0f * 2.0f - 1.0f;
	bool pen = false;

	for (int i = 0; i <= 256; i++) {
		float t = (float)i / 256.0f * SCOPE_TAU;
		int oct = i == 256 ? 7 : i / 32;
		float x = cx - ax * cosf(t), y;
		switch (SCOPE_MUX_SEL(o->mux)) {
		case SCOPE_MUX_COS: y = cy + ay * sinf(t); break;
		case SCOPE_MUX_SIN: y = cy - ay * cosf(t); break;
		case SCOPE_MUX_NSIN: y = cy + ay * cosf(t); break;
		default: y = cy; break;
		}
		int j = i * 64 / 256;   /* the step: a line's window (scope.h) lights steps 48 - w .. 47 + w */
		bool lit = o->mux != SCOPE_MUX_COS && o->mask >= 1 && o->mask <= SCOPE_WIN_MAX ? j >= 48 - o->mask && j < 48 + o->mask
		                                                                              : (o->mask >> oct & 1);
		if (!lit) {
			pen = false;
			continue;
		}
		fprintf(f, "%s%.1f %.1f", pen ? " L" : " M", (double)((x + 1) / 2 * (float)px),
		        (double)((1 - y) / 2 * (float)px));
		pen = true;
	}
}

static inline bool svg_list(const char *name, const struct scope_dl *dl, int px)
{
	FILE *f = fopen(name, "w");
	if (!f) return false;
	fprintf(f, "<svg xmlns='http://www.w3.org/2000/svg' width='%d' height='%d'><rect width='100%%' height='100%%' fill='#020802'/>", px, px);
	for (int i = 0; i < dl->n; i++) {
		const int every = dl->items[i].every > 1 ? dl->items[i].every : 1;
		fprintf(f, "<path fill='none' stroke='#5f5' stroke-width='2' stroke-linecap='round' opacity='%.2f' d='", every > 1 ? 0.35 + 0.65 / every : 1.0);
		svg_orbit(f, &dl->items[i], px);
		fprintf(f, "'/>\n");
	}
	fprintf(f, "</svg>\n");
	fclose(f);
	return true;
}
