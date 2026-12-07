// The firmware's picture code (firmware/common/scope: display list, font,
// clock faces, test pattern, Sound scene) as WebAssembly for the simulator.
// JS calls dl_begin(), then shapes or a scene, then reads dl_count() orbits
// at dl_items() (struct scope_orbit, 16 bytes each). Strings go through
// text_buf() as UTF-8.
#include <string.h>
#include "scope.h"

#define EXPORT __attribute__((used, visibility("default")))

static struct scope_dl dl;
static struct scope_sound snd;
static char text[512];

EXPORT char *text_buf(void) { return text; }
EXPORT int text_max(void) { return sizeof text; }

EXPORT void dl_begin(float ox, float oy, float bright)
{
	scope_dl_begin(&dl, ox, oy);
	dl.bright = bright;
}
EXPORT int dl_count(void) { return dl.n; }
EXPORT int dl_dropped(void) { return dl.dropped; }
EXPORT const struct scope_orbit *dl_items(void) { return dl.items; }
EXPORT int dl_item_size(void) { return sizeof(struct scope_orbit); }

EXPORT void dl_line(float x1, float y1, float x2, float y2) { scope_line(&dl, x1, y1, x2, y2); }
EXPORT void dl_ellipse(float cx, float cy, float rx, float ry, int mask) { scope_ellipse(&dl, cx, cy, rx, ry, (uint8_t)mask); }
EXPORT void dl_text(float x, float y, float h) { scope_text(&dl, text, x, y, h); }
EXPORT void dl_glyph(uint32_t cp, float x0, float y0, float s) { scope_glyph(&dl, cp, x0, y0, s); }
EXPORT float text_width(float h) { return scope_text_width(text, h); }

EXPORT int font_count(void) { return scope_font_count(); }
EXPORT uint32_t font_cp(int i) { return scope_font_cp(i); }
EXPORT int font_has(uint32_t cp) { return scope_font_has(cp); }
EXPORT float font_width(uint32_t cp) { return scope_font_width(cp); }

EXPORT void srand_scope(uint32_t seed) { scope_srand(seed); }

static struct scope_time tm(int year, int month, int day, int wday, int hour, int min, int sec, float frac)
{
	return (struct scope_time){ year, month, day, wday, hour, min, sec, frac, true };
}
EXPORT void scene_digital(int year, int month, int day, int wday, int hour, int min, int sec, float frac, int h12)
{
	struct scope_time t = tm(year, month, day, wday, hour, min, sec, frac);
	scope_scene_digital(&dl, &t, h12);
}
EXPORT void scene_analog(int year, int month, int day, int wday, int hour, int min, int sec, float frac)
{
	struct scope_time t = tm(year, month, day, wday, hour, min, sec, frac);
	scope_scene_analog(&dl, &t);
}
EXPORT void scene_test(void) { scope_scene_test(&dl); }

// Sound: set the state, then scene_sound(). Strings from text_buf().
EXPORT void snd_state(int on, int mode, int chip8580)
{
	snd.on = on;
	snd.mode = (uint8_t)mode;
	snd.chip8580 = chip8580;
	snd.digi_n = 0;
}
EXPORT uint8_t *snd_regs(void) { return snd.regs; }
EXPORT void snd_env(int i, float e) { if (i >= 0 && i < 3) snd.env[i] = e; }
EXPORT uint8_t *snd_digi_buf(void) { return snd.digi; }
EXPORT void snd_digi(int n, float rate) { snd.digi_n = n; snd.digi_rate = rate; }
// which: 0 name, 1 author, 2 hint
EXPORT void snd_text(int which)
{
	char *d = which == 0 ? snd.name : which == 1 ? snd.author : snd.hint;
	size_t size = which == 2 ? sizeof snd.hint : sizeof snd.name;
	strncpy(d, text, size - 1);
	d[size - 1] = 0;
}
EXPORT void scene_sound(float dt) { scope_scene_sound(&dl, &snd, dt); }
