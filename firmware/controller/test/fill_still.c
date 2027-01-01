/* The card of the copy to the USB stick (STORAGE) as the beam draws it: build-host/fill-N.svg (make fill-stills). Each after a few seconds of it */
#include <stdio.h>

#include "fill_card.h"
#include "svg.h"

int main(void)
{
	static const struct fill_view is[] = {
		{ .phase = FILL_STARTS }, { .phase = FILL_COMPARES, .kind = "TUNES" },
		{ .phase = FILL_COPIES, .kind = "GAMES", .file = 1, .files = 4, .done = 30, .total = 100 },
		{ .phase = FILL_COPIES, .kind = "TUNES", .file = 92, .files = 99, .done = 93, .total = 100 },
		{ .phase = FILL_DONE, .all = 103 }, { .phase = FILL_FAILED, .error = "THE SERVER DOESN'T ANSWER" } };
	static struct scope_dl dl;
	float t = 0;

	for (int i = 0; i < 6; i++) {
		char name[40];
		int most = 0;

		for (int k = 0; k < 200; k++, t += 0.02f) {
			scope_dl_begin(&dl, 0, 0);
			scope_dl_round(&dl, SCOPE_TUBE_R);
			scope_dl_gain(&dl, SCOPE_TUBE_GAIN_X, SCOPE_TUBE_GAIN_Y);
			fill_draw(&dl, &is[i], t);
			scope_dl_thin_limit(&dl, SCOPE_THIN_MAX_ORBITS);
			if (scope_dl_orbits(&dl) > most) most = scope_dl_orbits(&dl);
		}
		if (dl.dropped || most > SCOPE_ORBITS_PER_FRAME) { printf("too much: %d orbits\n", most); return 1; }
		snprintf(name, sizeof name, "build-host/fill-%d.svg", i);
		if (!svg_list(name, &dl, 480)) return 1;
		printf("%s: %d shapes, %d orbits, at most %d\n", name, dl.n, scope_dl_orbits(&dl), most);
	}
	return 0;
}
