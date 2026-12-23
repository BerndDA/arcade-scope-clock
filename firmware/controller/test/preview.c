/*
 * Host preview: the controller's menu as the beam would draw it: the first
 * page at its top and at SETTINGS, and the SETTINGS page (make preview:
 * build-host/menu-1..3.png), and the
 * calibration picture of @cal (build-host/cal.png) and @strokes (build-host/strokes.svg, docs/strokes.png). The clock, the Wi-Fi
 * state and the settings are stand-ins.
 */
#include <math.h>
#include <stdio.h>

#include "calib.h"
#include "menu.h"
#include "settings.h"
#include "sid_bus.h"
#include "strokes.h"
#include "timesync.h"

/* The menu's cartridges */
const char *vectrex_cart_name(void) { return "MINE STORM"; }
void vectrex_cart_step(int dir) { (void)dir; }
void sid_bus_mute(bool on) { (void)on; }
const char *gameboy_cart_name(void) { return "NO ROMS"; }
void gameboy_cart_step(int dir) { (void)dir; }

struct settings settings = {.scene = 1, .drift = true};

const char *timesync_state(void) { return "CONNECTED"; }
void sid_bus_speaker(bool on) { (void)on; }

static struct scope_dl dl;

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

int main(void)
{
	const int px = 800;
	for (int s = 0; s < 6; s++) {
		if (s == 1) menu_key(MENU_UP);   /* the first page's last line: SETTINGS */
		if (s == 2) menu_key(MENU_OK);   /* its page */
		scope_dl_begin(&dl, 0, 0);
		char name[64];
		if (s < 3) {
			menu_draw(&dl);
			snprintf(name, sizeof name, "build-host/menu-%d.svg", s + 1);
		} else if (s == 3) {
			calib_draw(&dl);
			snprintf(name, sizeof name, "build-host/cal.svg");
		} else if (s == 5) {
			const struct scope_snes t = {.title = "Song's title", .game = "Its game", .loaded = -1.0f, .index = 4, .count = 18, .seconds = 73, .length = 198};
			scope_scene_snes(&dl, &t);
			snprintf(name, sizeof name, "build-host/snes.svg");
		} else {
			strokes_draw(&dl);
			scope_dl_begin(&dl, 0, 0);
			strokes_draw(&dl);   /* the second time with the first one's orbits at its foot */
			snprintf(name, sizeof name, "build-host/strokes.svg");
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
