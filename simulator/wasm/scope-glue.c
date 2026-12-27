// The firmware's picture code (firmware/common/scope: display list, font,
// clock faces, test pattern, Sound scene, games) as WebAssembly for the simulator.
// JS calls dl_begin(), then shapes or a scene, then reads dl_count() orbits
// at dl_items() (struct scope_orbit, 16 bytes each). Strings go through
// text_buf() as UTF-8.
#include <string.h>
#include "crazy.h"
#include "game.h"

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
EXPORT void dl_round(float r) { scope_dl_round(&dl, r); }   /* the tube's round screen, 0: none */
EXPORT float tube_r(void) { return SCOPE_TUBE_R; }   /* the edge, in picture units: both tubes */
EXPORT void dl_gain(float gx, float gy) { scope_dl_gain(&dl, gx, gy); }   /* picture units to the outputs */
/* The tube's gain: tube 0 the DG7-32, 1 the DG7-74A; axis 0 X, 1 Y */
EXPORT float tube_gain(int tube, int axis)
{
	if (tube == 1) return axis ? SCOPE_DG7_74A_GAIN_Y : SCOPE_DG7_74A_GAIN_X;
	return axis ? SCOPE_DG7_32_GAIN_Y : SCOPE_DG7_32_GAIN_X;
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
EXPORT float randf_scope(void) { return scope_randf(); }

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
/* The crazy clock: a frame of dt seconds */
EXPORT void scene_crazy(int year, int month, int day, int wday, int hour, int min, int sec, float frac, float dt, int left, int right, int fire)
{
	struct scope_time t = tm(year, month, day, wday, hour, min, sec, frac);
	crazy_sounds(true);   /* the page has its own switch */
	crazy_update(dt, &t, (struct scope_input){ left, right, fire });
	crazy_draw(&dl, &t);
}
/* Its acts from files (scenes.js): their number, the one it would like now or -1, the buffer for its text */
static char act_text[24 * 1024 + 1];
EXPORT char *crazy_text(void) { return act_text; }
EXPORT int crazy_text_max(void) { return sizeof act_text - 1; }
EXPORT void crazy_files(int n) { crazy_more(n); }
EXPORT int crazy_file_wanted(void) { return crazy_wanted(); }
EXPORT void crazy_file(int size) { crazy_give(text, act_text, (size_t)size); }   /* its name in text_buf() */
EXPORT void crazy_play_file(int i) { crazy_act(CRAZY_ACTS + i); }
EXPORT int crazy_acts_so_far(void) { return crazy_count(); }
EXPORT const char *crazy_act_name(void) { return crazy_name(); }
EXPORT const char *crazy_act_error(void) { return crazy_error(); }
EXPORT void scene_test(void) { scope_scene_test(&dl); }
EXPORT void scene_tilt(float t) { scope_scene_tilt(&dl, t); }   /* tilted ellipses: the atom */
EXPORT void scene_spiral(float t, int turns) { scope_scene_spiral(&dl, t, turns); }   /* a spiral of quarter ellipses */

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

// Games: the sound effects they queue, then one block per game
EXPORT int sfx_take(void) { return scope_sfx_take(); }
EXPORT const char *sfx_name(int e) { return scope_sfx_name(e); }
static struct scope_input input(int left, int right, int fire) { return (struct scope_input){ left, right, fire }; }

EXPORT void cg_reset(int attract) { core_guard_reset(attract); }
EXPORT void cg_update(float dt, int left, int right, int fire) { core_guard_update(dt, input(left, right, fire)); }
EXPORT void scene_core_guard(void) { core_guard_draw(&dl); }

EXPORT void br_reset(int attract) { runner_reset(attract); }
EXPORT void br_update(float dt, int left, int right, int fire) { runner_update(dt, input(left, right, fire)); }
EXPORT int br_state(void) { return runner_state(); }
EXPORT int br_level(void) { return runner_level(); }
EXPORT int br_tune(void) { return runner_tune(); }
EXPORT void br_scenery(int on) { runner_scenery(on); }
EXPORT void scene_runner(void) { runner_draw(&dl); }

/* COMICS: the simulator copies a comics.bin into comic_buf(), then comic_load(size) */
static uint8_t comics[256 * 1024];
EXPORT uint8_t *comic_buf(void) { return comics; }
EXPORT int comic_max(void) { return sizeof comics; }
EXPORT int comic_load(int size) { comic_pack(size > 0 ? comics : 0, (uint32_t)size); return comic_count(); }
EXPORT void cx_reset(void) { comic_reset(); }
EXPORT void cx_update(float dt, int left, int right, int fire) { comic_update(dt, input(left, right, fire)); }
EXPORT void scene_comic(void) { comic_draw(&dl); }

EXPORT void rd_reset(int attract) { ring_diver_reset(attract); }
EXPORT void rd_update(float dt, int left, int right, int fire) { ring_diver_update(dt, input(left, right, fire)); }
EXPORT void scene_ring_diver(void) { ring_diver_draw(&dl); }

EXPORT void kw_reset(int attract) { kiwi_reset(attract); }
EXPORT void kw_update(float dt, int left, int right, int fire) { kiwi_update(dt, input(left, right, fire)); }
EXPORT void scene_kiwi(void) { kiwi_draw(&dl); }
EXPORT void kw_show(int i) { kiwi_show(i); }
EXPORT int kw_count(void) { return kiwi_answer_count; }

EXPORT void tr_reset(void) { trailer_reset(); }
EXPORT void tr_update(float dt, int left, int right, int fire) { trailer_update(dt, input(left, right, fire)); }
EXPORT void scene_trailer(void) { trailer_draw(&dl); }
