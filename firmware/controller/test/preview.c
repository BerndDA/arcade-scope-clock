/*
 * Host preview: the controller's menu as the beam would draw it, at three
 * cursor positions (make preview: build-host/menu-1..3.png), and the
 * calibration picture of @cal (build-host/cal.png). The clock, the Wi-Fi
 * state and the settings are stand-ins.
 */
#include <math.h>
#include <stdio.h>

#include "calib.h"
#include "menu.h"
#include "settings.h"
#include "timesync.h"

struct settings settings = {.scene = 1, .drift = true};

void clock_now(struct scope_time *t) { *t = (struct scope_time){2026, 12, 24, 4, 18, 30, 15, 0, true}; }
void clock_set_local(int year, int mon, int day, int hour, int min, int sec)
{
	(void)year, (void)mon, (void)day, (void)hour, (void)min, (void)sec;
}
const char *timesync_state(void) { return "CONNECTED"; }

static struct scope_dl dl;

/* An orbit as the beam runs it: x = cx - ax cos t, y follows the mux; lit by octant */
static void svg_orbit(FILE *f, const struct scope_orbit *o, int px)
{
	float ax = (float)o->sx / 65535.0f * SCOPE_SIZE_FULL, ay = (float)o->sy / 65535.0f * SCOPE_SIZE_FULL;
	float cx = (float)o->px / 4095.0f * 2.0f - 1.0f, cy = (float)o->py / 4095.0f * 2.0f - 1.0f;
	bool pen = false;

	for (int i = 0; i <= 256; i++) {
		float t = (float)i / 256.0f * SCOPE_TAU;
		int oct = i == 256 ? 7 : i / 32;
		float x = cx - ax * cosf(t), y;
		switch (o->mux) {
		case SCOPE_MUX_COS: y = cy + ay * sinf(t); break;
		case SCOPE_MUX_SIN: y = cy - ay * cosf(t); break;
		case SCOPE_MUX_NSIN: y = cy + ay * cosf(t); break;
		default: y = cy; break;
		}
		if (!(o->mask >> oct & 1)) {
			pen = false;
			continue;
		}
		fprintf(f, "%s%.1f %.1f", pen ? " L" : " M", (double)((x + 1) / 2 * (float)px),
		        (double)((1 - y) / 2 * (float)px));
		pen = true;
	}
}

int main(void)
{
	const int px = 800;
	static const int downs[] = {0, 5, 10};   /* cursor lines for the three pictures */

	for (int s = 0, at = 0; s < 4; s++) {
		while (s < 3 && at < downs[s]) {
			menu_key(MENU_DOWN);
			at++;
		}
		scope_dl_begin(&dl, 0, 0);
		char name[64];
		if (s < 3) {
			menu_draw(&dl);
			snprintf(name, sizeof name, "build-host/menu-%d.svg", s + 1);
		} else {
			calib_draw(&dl);
			snprintf(name, sizeof name, "build-host/cal.svg");
		}
		FILE *f = fopen(name, "w");
		if (!f) return 1;
		fprintf(f, "<svg xmlns='http://www.w3.org/2000/svg' width='%d' height='%d'>"
		           "<rect width='100%%' height='100%%' fill='#020802'/>"
		           "<path fill='none' stroke='#5f5' stroke-width='2' stroke-linecap='round' d='", px, px);
		for (int i = 0; i < dl.n; i++) svg_orbit(f, &dl.items[i], px);
		fprintf(f, "'/></svg>\n");
		fclose(f);
		printf("%s: %d shapes, %d orbits\n", name, dl.n, scope_dl_orbits(&dl));
	}
	return 0;
}
