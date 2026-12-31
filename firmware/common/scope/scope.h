/*
 * The picture side of the clock, shared by the controller and the simulator
 * (as WebAssembly): the display list, the vector font and the scenes. Portable C, single-precision float (the RP2350's FPU), no
 * platform code.
 *
 * Hardware model (scope-clock-design.md): one orbit = 8 PIO states at
 * 31.25 kHz = 32 µs. X always gets the sine, the DG409 gives Y cos
 * (circle/ellipse), sin (rising line), -sin (falling line) or 0 V. A DAC8812
 * (16 bit) scales X and Y, an MCP4922 (12 bit) sets the centre. An 8-bit
 * octant mask blanks eighths of the orbit.
 *
 * Coordinates: -1..1 on both axes, ±1 = ±2.5 V at the X/Y outputs.
 * Octants: octant 0 starts at the circle's leftmost point and the beam runs
 * clockwise over the top, so 0x0F is the top half.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SCOPE_ORBIT_HZ         31250
#define SCOPE_ORBITS_PER_FRAME 625     /* 20 ms */
#define SCOPE_SIZE_FULL        0.96f   /* ±6 V filter output × 0.4 summer gain / 2.5 V */
#define SCOPE_LREF             0.45f   /* path length per orbit that sets the brightness target */
#define SCOPE_TAU              6.28318531f
/* Text's short strokes on one pass in up to 4, in lists of at most 312
 * orbits (100 Hz passes): judged on the HM 412 with @letters, 2026-12-18.
 * Longer lists flicker with it, scope_dl_thin_limit turns it off there. */
#define SCOPE_TEXT_THIN        4
#define SCOPE_THIN_MAX_ORBITS  312

enum { SCOPE_MUX_COS, SCOPE_MUX_SIN, SCOPE_MUX_NSIN, SCOPE_MUX_ZERO };

/* An orbit's mux byte: bits 0-1 what Y gets (SCOPE_MUX_*), bits 2-7 the cosine
 * square wave's phase in steps of 1/64 orbit, 0 for the usual quarter orbit
 * ahead of the sine. With phase d, Y gets sin(t + 90° + d · 5.625°) in place of
 * cos t: a tilted ellipse (scope_ellipse_tilted). Lines use only the sine and
 * don't care. The filter (Q 20) follows a change of phase slowly, with a time
 * constant of Q / pi orbits (200 µs): the display list gives it that time
 * (lines drawn meanwhile, else dark orbits) before a shape on the cosine.
 *
 * Finer: the 4 bits above py's 12-bit code are sixteenths of a step, so the
 * whole phase (scope_orbit_phase) is in 1/1024 orbit (0.35°). The controller
 * dithers the square wave between the two steps from orbit to orbit, carrying
 * the remainder on (first-order sigma-delta); the filter averages over about
 * six orbits, so its phase lands in between. Read py through SCOPE_POS. */
#define SCOPE_MUX_SEL(m)      ((m) & 3)
#define SCOPE_MUX_PHASE(m)    ((m) >> 2)
#define SCOPE_PHASE_STEPS     64
#define SCOPE_PHASE_SUB       16                                       /* sixteenths of a step */
#define SCOPE_PHASE_UNITS     (SCOPE_PHASE_STEPS * SCOPE_PHASE_SUB)   /* 1024 per orbit */
#define SCOPE_POS(c)          ((c) & 0xFFF)                            /* a centre code without the phase or spiral bits */
/* px's bit 12: an orbit of a spiral (scope_spiral). The controller loads the
 * DACs at the orbit's four zero crossings, each time the axis that crosses
 * zero, so its sizes run on to the next orbit's without a jump: a spiral of
 * quarter ellipses. Read px through SCOPE_POS. */
#define SCOPE_POS_SPIRAL      0x1000
#define SCOPE_FILTER_Q        20.0f
#define SCOPE_PHASE_TOL       0.003f   /* what's left of a phase change when the shape starts, in output units (±1 = ±2.5 V) */

/* One shape, as core 0 sends it */
struct scope_orbit {
	uint16_t sx, sy;      /* DAC8812 size codes */
	uint16_t px, py;      /* MCP4922 centre codes */
	uint8_t mux;          /* SCOPE_MUX_*: what Y gets */
	uint8_t mask;         /* lit octants */
	uint8_t orbits;       /* repeats, 1..16: the same beam time per unit length */
	uint8_t every;        /* lit on one pass of the list in every (0 or 1: each pass); see scope_dl.thin */
	float path_len;       /* beam path per orbit (screen units) */
};

/* The cosine square wave's phase, 0 .. SCOPE_PHASE_UNITS - 1 */
static inline unsigned scope_orbit_phase(const struct scope_orbit *o)
{
	return (unsigned)SCOPE_MUX_PHASE(o->mux) * SCOPE_PHASE_SUB | (unsigned)o->py >> 12;
}
static inline void scope_orbit_set_phase(struct scope_orbit *o, unsigned p)
{
	o->mux = (uint8_t)(SCOPE_MUX_SEL(o->mux) | (p / SCOPE_PHASE_SUB % SCOPE_PHASE_STEPS) << 2);
	o->py = (uint16_t)(SCOPE_POS(o->py) | (p % SCOPE_PHASE_SUB) << 12);
}

/* Shapes per frame. A build may set it lower, the same for every file
 * of the build. */
#ifndef SCOPE_DL_MAX
#define SCOPE_DL_MAX 2048
#endif

/* The tubes. The scenes are laid out for a round screen whose edge is at
 * 1.3 picture units (SCOPE_TUBE_R) on both; the gain (picture units to the
 * ±2.5 V outputs, per axis) fits that to the tube.
 *   DG7-32: ±1 = the 50 mm picture, the screen is 70 mm. The phosphor
 *     doesn't quite reach the glass, so a little less than 1.4. Gain 1.
 *   DG7-74A (hardware/tube-board-74a, option C: gains 3.9k X, 6.8k Y): ±2.5 V
 *     = about 77 x 75 mm, the useful screen 68 mm. The edge, 34 mm, is 1.3
 *     picture units: X 34 / 38.5 / 1.3 = 0.679, Y 34 / 37.5 / 1.3 = 0.697
 *     (which also makes circles round). 1.3 x 0.679 = 0.88 at the outputs.
 * All to calibrate on the tube (its sensitivity is ±8 %). A build for the
 * DG7-74A defines SCOPE_TUBE_DG7_74A (the controller's default; make build TUBE=DG7-32 for the other). */
#define SCOPE_TUBE_R          1.3f
#define SCOPE_DG7_32_GAIN_X   1.0f
#define SCOPE_DG7_32_GAIN_Y   1.0f
#define SCOPE_DG7_74A_GAIN_X  0.679f
#define SCOPE_DG7_74A_GAIN_Y  0.697f
#ifdef SCOPE_TUBE_DG7_74A
#define SCOPE_TUBE_GAIN_X SCOPE_DG7_74A_GAIN_X
#define SCOPE_TUBE_GAIN_Y SCOPE_DG7_74A_GAIN_Y
#else
#define SCOPE_TUBE_GAIN_X SCOPE_DG7_32_GAIN_X
#define SCOPE_TUBE_GAIN_Y SCOPE_DG7_32_GAIN_Y
#endif

struct scope_dl {
	float ox, oy;         /* added to every centre (burn-in drift) */
	float bright;         /* scales the repeats of the shapes that follow; 1 normally */
	int thin;             /* > 1: a shape that wants less than one orbit (a short stroke) is shown
	                       * on one pass of the list in up to thin (every), so it isn't brighter
	                       * than the long ones; the pass rate drops for it by as much. 0 or 1:
	                       * every pass. Set to 0 by scope_dl_begin. */
	int text_thin;        /* the same for text (scope_text, scope_glyph, scope_glyph_map): the larger
	                       * of the two counts there. Set to SCOPE_TEXT_THIN by scope_dl_begin. */
	int text_window;      /* > 0: text's lines (and the Bluetooth rune's) lit only near their middle,
	                       * scope_dl_window with this pref. Set to 0 by scope_dl_begin. */
	float text_bright;    /* text's brightness (its repeats, thinning and windows) times this: for
	                       * windowed text, which is no brighter than a long shape. 1 by scope_dl_begin. */
	float round_r;        /* > 0: a round screen of this radius around 0, 0 (the tube): lines are
	                       * cut at it, octants of ellipses beyond it dropped. 0: no edge (a scope).
	                       * Kept by scope_dl_begin. */
	float box_x, box_y;   /* > 0: a scope's screen, this far to each side at the outputs, whatever the gain:
	                       * cut there as at round_r. Kept by scope_dl_begin. */
	float gain_x, gain_y; /* picture units to the outputs (the tube); 0 counts as 1, so a list
	                       * that never sets it is as before. Kept by scope_dl_begin. */
	int n, dropped;       /* dropped: shapes that didn't fit */
	uint16_t phase;       /* the cosine square's phase (scope_orbit_phase) of the last shape on the cosine */
	int phase_from;       /* the orbit after that shape: those from here on can change the phase */
	bool phase_nowait;    /* a test (the controller's @tilt): the phase changes with the shape itself, no
	                       * settling time at all. Set to false by scope_dl_begin. */
	struct scope_orbit items[SCOPE_DL_MAX];
};

/* Empty the list; ox, oy shift the whole picture. Sets bright to 1, thin to 0,
 * text_thin to SCOPE_TEXT_THIN, text_window to 0, text_bright to 1. */
void scope_dl_begin(struct scope_dl *dl, float ox, float oy);
/* The round screen's radius (SCOPE_TUBE_R), or 0 for none */
void scope_dl_round(struct scope_dl *dl, float r);
/* A scope's screen: its half width and height at the outputs, or 0, 0 for none */
void scope_dl_box(struct scope_dl *dl, float x, float y);
/* Picture units to the outputs, per axis: the tube's SCOPE_*_GAIN_*, 1 for a scope.
 * Centres (the drift too) and sizes are scaled; the round edge and the
 * brightness (path_len) stay in picture units. */
void scope_dl_gain(struct scope_dl *dl, float gx, float gy);
/* How far to each side a scene that likes width may go, in picture units: on a scope's screen (scope_dl_box)
 * to its edges, with room for the drift; else tube, what suits the round screen */
float scope_dl_reach(const struct scope_dl *dl, float tube);
/* The screen's edge, faint, to see where it ends; it stays put, whatever the drift. Round: a
 * circle at SCOPE_TUBE_R, sized by the list's gain, in SCOPE_EDGE_ORBITS orbits (a long shape has
 * 16). Else a scope's 10 x 8 cm at 0.5 V/cm: the outputs' ±1 and ±0.8, whatever the gain. */
#define SCOPE_EDGE_IN      0.995f   /* just inside: at the edge itself the circle would be cut */
#define SCOPE_EDGE_ORBITS  3
#define SCOPE_SCREEN_X     1.0f
#define SCOPE_SCREEN_Y     0.8f
/* The gains that fit a picture into it: a scene laid out for ±1 (and the drift, 0.03), wider than
 * high if it likes; and a round one, made for the tube's SCOPE_TUBE_R */
#define SCOPE_FIT_GAIN     0.77f
#define SCOPE_FIT_ROUND    (SCOPE_SCREEN_Y / SCOPE_TUBE_R)
void scope_edge_mark(struct scope_dl *dl, bool round);
/* A list over max_orbits (SCOPE_THIN_MAX_ORBITS) shows every shape on every
 * pass: its passes are too slow to leave some out (thin) without flicker */
void scope_dl_thin_limit(struct scope_dl *dl, int max_orbits);
/* Total orbits: over SCOPE_ORBITS_PER_FRAME the frame stretches past 20 ms */
int scope_dl_orbits(const struct scope_dl *dl);
/* What an orbit draws, back in picture units (gain and drift taken out, to
 * the DACs' steps): centre and size. The beam in octant k, phase phi from
 * k * 45 degrees: x = cx - rx cos phi, y = cy + ry times sin phi (SCOPE_MUX_COS),
 * -cos phi (SIN: a rising line), cos phi (NSIN: falling) or 0 (ZERO). For
 * a picture elsewhere (the pad's screen). */
void scope_orbit_shape(const struct scope_dl *dl, const struct scope_orbit *o, float *cx, float *cy, float *rx, float *ry);

void scope_ellipse(struct scope_dl *dl, float cx, float cy, float rx, float ry, uint8_t mask);
void scope_circle(struct scope_dl *dl, float cx, float cy, float r, uint8_t mask);
/* An ellipse with half axes a along angle (radians, counter-clockwise from +X)
 * and b across it: the cosine square wave's phase shifted (see SCOPE_MUX_PHASE),
 * in 1/1024 orbit. The mask's
 * octants are the orbit's: octant 0 starts at the leftmost point, the beam runs
 * clockwise. A change of phase costs settling time (dark orbits unless lines
 * fill it): draw shapes of one phase together, and call scope_dl_settle last. */
void scope_ellipse_tilted(struct scope_dl *dl, float cx, float cy, float a, float b, float angle, uint8_t mask);
/* A spiral round cx, cy: turns orbits, the radius growing evenly from r0 to
 * r1 (picture units), drawn from the inside out, clockwise. Each orbit is one
 * turn, each quarter a quarter ellipse; then one dark orbit, the spiral's end
 * (the controller interpolates to it). Not cut at a round screen: keep it
 * inside. Upright only. */
void scope_spiral(struct scope_dl *dl, float cx, float cy, float r0, float r1, int turns);
/* The end of a list with tilted ellipses: the list is shown over and over, so
 * the filter needs time from its last phase back to its first */
void scope_dl_settle(struct scope_dl *dl);
void scope_line(struct scope_dl *dl, float x1, float y1, float x2, float y2);
/* The radio's mark, centred on x, y: the Bluetooth rune, h high (the controller
 * shows it while the gamepad is connected), or without it a dot; and 0 to 3
 * waves on its right (the Wi-Fi). With them it is 1.3 h wide, x its middle */
void scope_radio_mark(struct scope_dl *dl, float x, float y, float h, bool rune, int waves);
/* UTF-8 text, centred on x, y; h is the cap height */
void scope_text(struct scope_dl *dl, const char *s, float x, float y, float h);
float scope_text_width(const char *s, float h);
/* Only the characters the font can draw (others as a space), runs of spaces
 * as one, trimmed, at most max characters (sound.c) */
void scope_text_clean(char *out, size_t size, const char *s, int max);
/* One glyph with its cell's origin (baseline, left) at x0, y0; s = half the cap height */
void scope_glyph(struct scope_dl *dl, uint32_t cp, float x0, float y0, float s);
/* The same through a projection (a letter turned in space): map moves a point
 * x, y of the flat picture to the screen. Lines stay lines; arcs, which the
 * hardware can't tilt, become chords. Arcs are as bright as lines here (in
 * scope_glyph half as bright: a line is drawn out and back). map NULL: flat,
 * with real arcs. */
typedef void (*scope_map_fn)(const void *ctx, float *x, float *y);
void scope_glyph_map(struct scope_dl *dl, uint32_t cp, float x0, float y0, float s, scope_map_fn map, const void *ctx);
/* Dark orbits until the list is orbits long. A short list is shown again at
 * once, so a stroke's brightness is its share of the list: repeating all of
 * them more often changes nothing unless the length is fixed. */
void scope_dl_fill(struct scope_dl *dl, int orbits);
/*
 * Lines lit only where the beam runs fastest (an experiment, @strokes). A line
 * is the sine swinging out and back, so the beam slows down and stops at its
 * ends: short strokes, and the ends of every line, come out bright. A line's
 * mask (mux SIN, NSIN, ZERO; the ellipses' stays an octant mask) of 1 to
 * SCOPE_WIN_MAX lights only that many steps (of 64 an orbit, 0.5 us) on each
 * side of the line's middle on the way back (phase 270 degrees); 0xFF lights
 * all of it, 0 none. scope_dl_window turns the lines from item from on into
 * such: the swing longer by 1 / sin(w pi / 32), so the w steps cover just the
 * stroke, and w times the orbits chosen so the beam time per length is that
 * of a long shape (SCOPE_LREF; times dl->bright), near pref steps (the beam within cos(pref pi /
 * 32) of its top speed). A stroke too short for that even at one step stays
 * too bright, shown on one pass in up to 4 instead.
 */
#define SCOPE_WIN_MAX 16
void scope_dl_window(struct scope_dl *dl, int from, int pref);
/* The same only for the lines from item from on that want less than one orbit (at dl->bright): a whole one
 * would make them brighter than a long line. They take one orbit as before, lit only for their share, on
 * every pass: no flicker, unlike thin, and no more orbits. Longer lines stay whole. For a dim background. */
void scope_dl_window_short(struct scope_dl *dl, int from);

/* The font: unit cell 1 wide (see scope_font_width), 2 high, baseline 0,
 * x-height 1.2, descenders to -0.7. Lowercase without a glyph falls back to
 * capitals. */
bool scope_font_has(uint32_t cp);
float scope_font_width(uint32_t cp);  /* 1 for characters without an entry */
int scope_font_count(void);
uint32_t scope_font_cp(int i);        /* in the font's order */
/* Decode one UTF-8 character and advance *s; bad bytes come back as themselves */
uint32_t scope_utf8_next(const char **s);

/* Small PRNG for the scenes (xorshift32) */
void scope_srand(uint32_t seed);
uint32_t scope_rand(void);
float scope_randf(void);              /* 0 <= x < 1 */

/* ---- Scenes ---- */

struct scope_time {
	int year, month, day;   /* month 1..12 */
	int wday;               /* 0 = Sunday */
	int hour, min, sec;
	float frac;             /* fraction of the second */
	bool set;               /* false: the clock doesn't know the time yet */
};

void scope_scene_digital(struct scope_dl *dl, const struct scope_time *t, bool h12);
void scope_scene_analog(struct scope_dl *dl, const struct scope_time *t);
/* The test pattern: for the scope's ±1; on a tube scaled to its edge, plus a circle at 0.98 of it */
void scope_scene_test(struct scope_dl *dl);
/* The trailer's Giana (trailer.c), her feet at x, y; size: one of her 24 pixels. run: her steps' phase, 0: she stands;
 * kick: 0..1; arm: its angle; punk: how far her spikes stand out, 0: the bow and the skirt */
void scope_giana(struct scope_dl *dl, float x, float y, float size, bool right, float run, float kick, float arm, float punk);
/* Tilted ellipses (tilt.c): an atom whose three orbits turn slowly, t in seconds */
void scope_scene_tilt(struct scope_dl *dl, float t);
/* A spiral of quarter ellipses (spiral.c), turning: turns of it, t in seconds */
void scope_scene_spiral(struct scope_dl *dl, float t, int turns);

/* Sound: drawn only from what the firmware knows, the SID registers it wrote
 * plus an envelope model */
enum { SCOPE_SND_IDLE, SCOPE_SND_DRIVER, SCOPE_SND_TUNE };

struct scope_sound {
	bool on;                /* false: "SOUND OFF" and hint */
	char hint[40];          /* what to do to turn it on */
	uint8_t mode;           /* SCOPE_SND_* */
	bool chip8580;          /* for the filter's cutoff curve */
	uint8_t regs[25];       /* SID registers as written */
	float env[3];           /* envelope model, 0..255 */
	char name[72], author[72];  /* the tune's, UTF-8 */
	int digi_n;             /* 0, or samples of the volume nibble in digi[] */
	uint8_t digi[256];
	float digi_rate;        /* their rate in Hz */
};

/* dt: time since the last frame (the spectrum bars fall at 1.6 per second) */
void scope_scene_sound(struct scope_dl *dl, const struct scope_sound *snd, float dt);

/* Web radio (radio.c): the station, the song (the stream's "Artist - Title"
 * in two lines), the sound's waveform and spectrum from its samples, and the
 * station's number between two arrows */
struct scope_radio {
	char station[40];       /* UTF-8 */
	char title[128];        /* what plays, UTF-8; may be empty */
	char state[40];         /* empty while it plays; else "CONNECTING", "NO WI-FI: @WIFI", ... */
	float progress;         /* 0..1: a bar under the state (buffering), or < 0 for none */
	int index, count;       /* station index of count, from 1 */
	int n;                  /* samples in wave[], the latest first-to-last */
	float wave[512];        /* -1..1 */
	float rate;             /* their rate in Hz */
};
void scope_scene_radio(struct scope_dl *dl, const struct scope_radio *r, float dt);

/* SNES TUNES (snes.c) */
struct scope_snes_voice {
	float note;             /* as MIDI, 69: 440 Hz; < 0: no pitch, a drum */
	float level;            /* 0..1 */
	float pan;              /* -1 left .. 1 right */
	bool struck;            /* a note began since the last picture */
};
struct scope_snes {
	struct scope_snes_voice voice[8];
	float now;              /* the song's time in seconds; back to the begin: a new song */
	const char *title, *game;   /* the song's */
	const char *state;      /* NULL while it plays; else "LOADING", ... */
	float loaded;           /* 0..1: a bar under the state, or < 0 for none */
	int index, count;       /* song index of count, from 1 */
	int seconds, length;    /* how far it is; with its fading out */
};
void scope_scene_snes(struct scope_dl *dl, const struct scope_snes *s);

/* MOD TUNES (tracker.c) */
#define SCOPE_MOD_WAVE 19
#define SCOPE_MOD_ROWS 7                        /* of the pattern; the one that plays in the middle */
#define SCOPE_MOD_CHANNELS 32
#define SCOPE_MOD_OFF 1         /* a note's end */
struct scope_mod_cell { uint8_t note, sample; };        /* as MIDI, 60: C-2, the trackers' name; 0: none */
struct scope_mod {
	int channels;           /* 1..32; the notes' names only up to 8 */
	int8_t wave[SCOPE_MOD_CHANNELS][SCOPE_MOD_WAVE];        /* what each plays */
	struct scope_mod_cell cell[SCOPE_MOD_ROWS][SCOPE_MOD_CHANNELS];
	int row, rows;          /* the one that plays, of so many */
	const char *title;
	const char *state;      /* NULL while it plays; else "LOADING", ... */
	int index, count;       /* song index of count, from 1 */
	int seconds, length;
};
void scope_scene_mod(struct scope_dl *dl, const struct scope_mod *s);

/* WEATHER (weather.c): now, and the next days; text only for temperatures and weekdays */
#define SCOPE_WEATHER_DAYS 3
#define SCOPE_WEATHER_LOOP 100.0f               /* seconds: t may start again there without a jump */
enum scope_sky { SCOPE_SKY_CLEAR, SCOPE_SKY_PARTLY, SCOPE_SKY_CLOUDY, SCOPE_SKY_FOG, SCOPE_SKY_DRIZZLE, SCOPE_SKY_RAIN, SCOPE_SKY_SHOWERS,
                 SCOPE_SKY_SNOW, SCOPE_SKY_THUNDER, SCOPE_SKY_COUNT };
struct scope_weather {
	int temp, code;         /* whole degrees; the WMO's weather code, 0..99 */
	bool night;             /* a moon for the sun; the days always have the sun */
	struct { int wday, code, high, low; } day[SCOPE_WEATHER_DAYS];   /* wday 0 = Sunday */
};
enum scope_sky scope_weather_sky(int code);     /* an unknown one: cloudy */
/* One pictogram, its middle at x, y, size to each side */
void scope_weather_icon(struct scope_dl *dl, enum scope_sky sky, bool night, float x, float y, float size, float t);
void scope_scene_weather(struct scope_dl *dl, const struct scope_weather *w, float t);

/* A menu page (menu.c): the title, up to 9 lines at a time (the list scrolls
 * to keep sel in view; *top, kept by the caller, is the first line shown),
 * the cursor on sel, arrows around sel's value when it can be changed, and a
 * hint at the bottom (or NULL). A line without a value is an action. */
struct scope_menu_line {
	const char *label;
	const char *value;      /* NULL or "": none */
	bool edit;              /* left/right change the value */
};
void scope_menu_draw(struct scope_dl *dl, const char *title, const struct scope_menu_line *lines, int n, int sel,
                     int *top, const char *hint);

/* ---- a C64 sprite as strokes (sprite.c) ---- */
#define SCOPE_SPRITE_MAX 56     /* shapes a sprite gets at most (traced coarser until it fits) */
enum { SCOPE_SPRITE_OUTLINE, SCOPE_SPRITE_INNER, SCOPE_SPRITE_SPOT };
struct scope_sprite_shape {
	uint8_t kind;           /* a line on the outline or inside; a spot: an ellipse */
	uint8_t v[4];           /* quarter pixels from the sprite's top left: x1 y1 x2 y2, or cx cy rx ry */
};
/* The borders between a sprite's colours (63 bytes: hires, or multicolour with mc1, mc2), and small spots as
 * ellipses. Kept for the last 16 sprites (by their pixels, not their colours). Returns how many; *shapes points into what is kept */
int scope_sprite_trace(const uint8_t *data, bool multi, uint8_t colour, uint8_t mc1, uint8_t mc2,
                       const struct scope_sprite_shape **shapes);
/* The same for any picture of SCOPE_SPRITE_W x SCOPE_SPRITE_H pixels: a colour from 0 to 15 each, -1: nothing */
#define SCOPE_SPRITE_W 24
#define SCOPE_SPRITE_H 21
int scope_sprite_trace_pixels(const int8_t *pixels, const struct scope_sprite_shape **shapes);
/* Draws them with the sprite's top left at x, y, size picture units a pixel; the borders inside at inner times
 * the brightness */
void scope_sprite_draw(struct scope_dl *dl, const struct scope_sprite_shape *s, int n, float x, float y, float size, float inner);
