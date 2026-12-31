/* The update card as the beam draws it: build-host/sidkick-N.svg (make sidkick-stills) */
#include <stdio.h>

#include "sidkick_card.h"
#include "svg.h"

int main(void)
{
	static const struct { struct sidkick_view v; float t; } is[] = {
		{ { SIDKICK_READY, 0, 0, 3, "" }, 1.2f }, { { SIDKICK_WRITES, 5, 9, 3, "SNES" }, 1.15f },
		{ { SIDKICK_DONE, 9, 9, 3, "SNES" }, 0 }, { { SIDKICK_FAILED, 4, 9, 3, "THE MAC STOPPED" }, 0.2f } };
	static struct scope_dl dl;

	for (int i = 0; i < 4; i++) {
		char name[40];
		scope_dl_begin(&dl, 0, 0);
		scope_dl_round(&dl, SCOPE_TUBE_R);
		scope_dl_gain(&dl, SCOPE_TUBE_GAIN_X, SCOPE_TUBE_GAIN_Y);
		sidkick_draw(&dl, &is[i].v, is[i].t);
		scope_dl_thin_limit(&dl, SCOPE_THIN_MAX_ORBITS);
		snprintf(name, sizeof name, "build-host/sidkick-%d.svg", i + 1);
		if (!svg_list(name, &dl, 480)) return 1;
		printf("%s: %d shapes, %d orbits\n", name, dl.n, scope_dl_orbits(&dl));
	}
	return 0;
}
