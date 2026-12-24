/* F-Zero's words and its scenes beside the race: fzmenus.h */
#include "fzmenus.h"

#include <math.h>
#include <string.h>

#include "fzdraw.h"
#include "scope.h"

#define TAU 6.2831853f
#define COUNT(a) ((int)(sizeof(a) / sizeof(a)[0]))

/* What is on the screen: $54 the scene, $55 its step, $5A the cursor, $52 the car chosen */
enum { TITLE = 0, MENUS = 1, RACE = 2, RESULTS = 3 };
enum { CAR = 1, SHEET = 2, RIVAL = 4, LEAGUE = 5, CLASS = 6 };   /* of MENUS */
enum { NAME = 0, COURSE = 1 };                                   /* of RACE: 2 before the start, 3 on the way, 5 GIVE UP?, 6 YOU LOST */

bool fz_racing(const uint8_t *ram) { return ram[0x54] == RACE && ram[0x55] >= 2; }
bool fz_course(const uint8_t *ram) { return ram[0x54] == RACE && ram[0x55] < 2; }

/* ---- Text: the clock's own font, by a list of its own, as shapes */
#ifdef FZ_TEXT_LIST
struct scope_dl *FZ_TEXT_LIST(void);
#endif
static void text(const char *s, float x, float y, float h, int part)
{
#ifdef FZ_TEXT_LIST   /* the Pico: a list of the beam's that is free */
	struct scope_dl *const dl = FZ_TEXT_LIST();
#else
	static struct scope_dl own, *const dl = &own;
#endif
	scope_dl_begin(dl, 0.0f, 0.0f);
	scope_dl_round(dl, 0.0f);
	scope_dl_gain(dl, 0.5f, 0.5f);
	scope_text(dl, s, x, y, h);
	for (int i = 0; i < dl->n; i++) {
		const struct scope_orbit *o = &dl->items[i];
		const int sel = SCOPE_MUX_SEL(o->mux);
		float cx, cy, rx, ry;
		scope_orbit_shape(dl, o, &cx, &cy, &rx, &ry);
		if (!o->mask) continue;
		if (sel == SCOPE_MUX_COS) fz_ellipse(cx, cy, rx, ry, o->mask, part);
		else if (sel == SCOPE_MUX_NSIN) fz_line(cx - rx, cy + ry, cx + rx, cy - ry, part);
		else if (sel == SCOPE_MUX_SIN) fz_line(cx - rx, cy - ry, cx + rx, cy + ry, part);
		else fz_line(cx - rx, cy, cx + rx, cy, part);
	}
}
static void text_l(const char *s, float x, float y, float h, int part) { text(s, x + 0.5f * scope_text_width(s, h), y, h, part); }

static void arrow(float x, float y, float h)   /* a cursor, pointing right */
{
	fz_line(x, y - 0.5f * h, x, y + 0.5f * h, FZ_HERO);
	fz_line(x, y + 0.5f * h, x + 0.7f * h, y, FZ_HERO);
	fz_line(x + 0.7f * h, y, x, y - 0.5f * h, FZ_HERO);
}

/* ---- The game's words: 8 x 16 letters, two sprites each, their table's copy at $0200 (x, y, tile, attributes) and
 * $0400 (x' ninth bit, large) */
#define MESSAGE 20   /* over a race the words have the first sprites, behind them come digits and cars */
struct word { float x, y; int n, tag; char s[24]; };   /* the game's pixels: the first letter's left, the middle */

static char letter(unsigned tile)
{
	static const struct { uint16_t from; char s[17]; } row[] = {
		{0x164, "ABCDEFGHIJKL"}, {0x180, "0123456789MNOPIR"}, {0x1A0, "STUVWY  '?"}, {0x1B8, "\""}};
	for (int i = 0; i < COUNT(row); i++)
		if (tile >= row[i].from && tile < row[i].from + strlen(row[i].s)) {
			const char c = row[i].s[tile - row[i].from];
			return tile == 0x16C || c == ' ' ? 0 : c;   /* 16C isn't seen yet */
		}
	return 0;
}

static int words(struct word *w, int max, const uint8_t *ram, int from, int to)
{
	struct { int16_t x, y; char c; } l[128], t;
	int n = 0, m = 0;
	for (int i = from; i < to; i++) {
		const uint8_t *q = ram + 0x200 + 4 * i, high = ram[0x400 + i / 4] >> 2 * (i % 4) & 3;
		const unsigned tile = q[2] | (q[3] & 1u) << 8;
		const char c = tile == 0x1AB ? '.' : letter(tile);   /* the stop is a lower half without an upper */
		if (!c || high || q[1] >= 0xE0) continue;
		t.x = q[0]; t.y = (int16_t)(c == '.' ? q[1] - 8 : q[1]); t.c = c;
		int k = n++;
		for (; k > 0 && (l[k - 1].y > t.y || (l[k - 1].y == t.y && l[k - 1].x > t.x)); k--) l[k] = l[k - 1];
		l[k] = t;
	}
	for (int i = 0; i < n; i++) {
		const int gap = i && l[i].y == l[i - 1].y ? l[i].x - l[i - 1].x : 999;
		if (gap > 20 || w[m - 1].n > COUNT(w->s) - 4) {   /* further than one space: a word of its own */
			if (m == max) break;
			w[m].x = l[i].x; w[m].y = (float)l[i].y + 8.0f; w[m++].n = 0;
		} else if (gap > 12) {
			w[m - 1].s[w[m - 1].n++] = ' ';
		}
		w[m - 1].s[w[m - 1].n++] = l[i].c;
		w[m - 1].s[w[m - 1].n] = 0;
	}
	return m;
}

#define PX (1.3f / 128.0f)
#define H 0.108f            /* one letter to 8 pixels, as in the game */
static float across(float x) { return (x - 128.0f) * PX; }

static void message(const char *s, float x, float y, float h, int part)   /* on the road: what is behind it makes room */
{
	const float w = 0.5f * scope_text_width(s, h) + 0.03f;
	text(s, x, y, h, part);
	fz_hide(x - w, x + w, y - 0.5f * h - 0.03f, y + 0.5f * h + 0.03f);
}

static void race_words(const uint8_t *ram, bool wide)
{
	const uint8_t *q = ram + 0x200, *high = ram + 0x400;
#define X(i) ((float)(q[4 * (i)] - (high[(i) / 4] >> 2 * ((i) % 4) & 1 ? 256 : 0)))
#define BIG(i, t) (high[(i) / 4] >> 2 * ((i) % 4) & 2 && q[4 * (i) + 2] == (t) && q[4 * (i) + 1] < 0xE0)
	const float mid = wide ? 0.14f : 0.18f;   /* the game's line 80 */
	if (BIG(0, 0x66)) message("READY", across(X(0) + 40.0f), mid, 0.20f, FZ_HERO);
	if (BIG(0, 0x60)) message("GO", across(X(0) + 24.0f), mid, 0.24f, FZ_HERO);
	if (BIG(6, 0x66)) message("!!", across(X(6) + 8.0f), mid, 0.24f, FZ_HERO);
#undef BIG
	struct word w[6];
	int n = words(w, COUNT(w), ram, 0, MESSAGE);
	if (ram[0x55] == 5) n += words(w + n, COUNT(w) - n, ram, 52, 56);   /* GIVE UP?: its NO has no place among them */
	for (int i = 0; i < n; i++) message(w[i].s, across(w[i].x) + 0.5f * scope_text_width(w[i].s, H), mid + (80.0f - w[i].y) * 0.78f * PX, H, FZ_HERO);
	if (ram[0x55] == 5) for (int i = 56; i < 60; i += 2) {   /* GIVE UP?: the brackets around YES or NO */
		const unsigned t = q[4 * i + 2];
		if ((t != 0xAA && t != 0xBA) || q[4 * i + 1] >= 0xE0) continue;
		const float x = across(X(i) + 4.0f), y = mid + (80.0f - (float)q[4 * i + 1] - 8.0f) * 0.78f * PX, in = t == 0xAA ? 0.03f : -0.03f;
		fz_line(x, y - 0.07f, x, y + 0.07f, FZ_HERO);
		fz_line(x, y + 0.07f, x + in, y + 0.07f, FZ_HERO);
		fz_line(x, y - 0.07f, x + in, y - 0.07f, FZ_HERO);
	}
#undef X
}

/* ---- The other scenes */
struct sheet { const char *name, *engine, *power, *speed, *weight; uint8_t curve[7]; };   /* speed at 0, 1/6 ... of the time, in 255ths */
static const struct sheet sheets[4] = {   /* in the menu's order, which is that of FZ_FALCON ... */
	{"BLUE FALCON", "BF-2001x4", "3200ps", "457km/h", "1260kg", {0, 160, 195, 214, 224, 224, 224}},
	{"GOLDEN FOX", "GF-2614x4", "2950ps", "438km/h", "1020kg", {0, 205, 212, 212, 212, 212, 212}},
	{"WILD GOOSE", "ES-8302x3", "3670ps", "462km/h", "1620kg", {0, 118, 150, 175, 196, 215, 220}},
	{"FIRE STINGRAY", "RS-5025x2", "3800ps", "478km/h", "1960kg", {0, 88, 125, 158, 189, 218, 246}},
};
static const uint8_t chosen[4] = {FZ_FALCON, FZ_GOOSE, FZ_FOX, FZ_STINGRAY};   /* by $52 */

static void turning(int type, float x, float y, float unit, unsigned frame, int part)
{
	fz_solid(type, x, y, unit, (float)(frame % 360u) * (TAU / 360.0f) - 0.25f * TAU, part);
}

static void cars(int car, unsigned frame)   /* the four at the left, the chosen one turning */
{
	for (int i = 0; i < 4; i++) {
		const float y = 0.48f - 0.36f * (float)i;
		if (i == car) turning(i, -0.86f, y, 0.0135f, frame, FZ_HERO);
		else fz_solid(i, -0.86f, y, 0.0085f, 0.0f, FZ_BACK);
	}
	arrow(-1.16f, 0.50f - 0.36f * (float)car, 0.09f);
}

#define LEFT -0.50f
#define RIGHT 1.00f
static void panel(const char *title)   /* the frame, with the title in its upper edge */
{
	const float w = 0.5f * scope_text_width(title, 0.13f) + 0.05f, m = 0.5f * (LEFT + RIGHT), top = 0.72f;
	text(title, m, top, 0.13f, FZ_OTHERS);
	fz_line(m - w, top, LEFT, top, FZ_FIELD);
	fz_line(LEFT, top, LEFT, -0.80f, FZ_FIELD);
	fz_line(LEFT, -0.80f, RIGHT, -0.80f, FZ_FIELD);
	fz_line(RIGHT, -0.80f, RIGHT, top, FZ_FIELD);
	fz_line(RIGHT, top, m + w, top, FZ_FIELD);
}

static void data(int car, int answer)   /* answer: 0 YES, 1 NO, -1 not asked */
{
	const struct sheet *s = &sheets[car];
	const struct { const char *what, *is; } row[] = {{"ENGINE", s->engine}, {"POWER", s->power}, {"SPEED", s->speed}, {"WEIGHT", s->weight}};
	panel(s->name);
	for (int i = 0; i < COUNT(row); i++) {
		const float y = 0.53f - 0.13f * (float)i;
		text_l(row[i].what, LEFT + 0.10f, y, 0.075f, FZ_FIELD);
		text_l(row[i].is, 0.30f, y, 0.075f, FZ_OTHERS);
	}
	const float x0 = LEFT + 0.14f, x1 = RIGHT - 0.14f, y0 = -0.52f, h = 0.50f;
	fz_line(x0, y0, x1, y0, FZ_FIELD);
	fz_line(x0, y0, x0, y0 + h, FZ_FIELD);
	const float dx = (x1 - x0 - 0.06f) / 6.0f;
	for (int i = 1; i < 7; i++) fz_line(x0 + dx * (float)(i - 1), y0 + h * (float)s->curve[i - 1] / 255.0f, x0 + dx * (float)i, y0 + h * (float)s->curve[i] / 255.0f, FZ_HERO);
	if (answer < 0) {
		text("SELECT YOUR CAR", 0.25f, -0.66f, 0.09f, FZ_FIELD);
		return;
	}
	text("YES", 0.0f, -0.66f, 0.10f, answer ? FZ_BACK : FZ_HERO);
	text("NO", 0.5f, -0.66f, 0.10f, answer ? FZ_HERO : FZ_BACK);
	arrow(answer ? 0.32f : -0.22f, -0.66f, 0.09f);
}

static void league(const uint8_t *ram)
{
	static const char *const leagues[3] = {"KNIGHT LEAGUE", "QUEEN LEAGUE", "KING LEAGUE"};
	static const char *const classes[3] = {"BEGINNER", "STANDARD", "EXPERT"};
	const bool second = ram[0x55] == CLASS;
	const int l = (second ? ram[0x90] : ram[0x5A]) % 3, c = second ? ram[0x5A] % 3 : 0;
	panel("SELECT");
	text_l("LEAGUE", LEFT + 0.10f, 0.50f, 0.10f, FZ_FIELD);
	for (int i = 0; i < 3; i++) text_l(leagues[i], LEFT + 0.24f, 0.31f - 0.16f * (float)i, 0.10f, i != l ? FZ_BACK : second ? FZ_OTHERS : FZ_HERO);
	text_l("CLASS", LEFT + 0.10f, -0.26f, 0.10f, FZ_FIELD);
	text_l(classes[c], LEFT + 0.24f, -0.45f, 0.10f, second ? FZ_HERO : FZ_BACK);
	arrow(LEFT + 0.10f, second ? -0.45f : 0.31f - 0.16f * (float)l, 0.09f);
}

static void rival(const uint8_t *ram, unsigned frame)
{
	static const uint8_t who[4] = {FZ_FALCON, FZ_GOOSE, FZ_FOX, FZ_STINGRAY};
	const int at = ram[0x5A];
	panel("RIVAL");
	for (int i = 0; i < 4; i++) {
		const float x = i & 1 ? 0.65f : -0.05f, y = i & 2 ? -0.14f : 0.32f;
		if (i == at) turning(who[i], x, y, 0.0135f, frame, FZ_HERO); else fz_solid(who[i], x, y, 0.0105f, 0.0f, FZ_BACK);
	}
	text("NO RIVAL", 0.25f, -0.58f, 0.11f, at > 3 ? FZ_HERO : FZ_BACK);
	if (at > 3) arrow(-0.24f, -0.58f, 0.09f); else arrow(at & 1 ? 0.33f : -0.37f, at & 2 ? -0.12f : 0.34f, 0.09f);
}

static void title(const uint8_t *ram, unsigned frame)
{
	const bool practice = ram[0x5A] & 1;
	text("F-ZERO", 0.0f, 0.60f, 0.38f, FZ_OTHERS);
	text("GRAND PRIX", 0.0f, 0.24f, 0.13f, practice ? FZ_BACK : FZ_HERO);
	text("PRACTICE", 0.0f, 0.04f, 0.13f, practice ? FZ_HERO : FZ_BACK);
	arrow(-0.68f, practice ? 0.04f : 0.24f, 0.11f);
	/* a road, its lamps coming nearer */
	const float hz = -0.12f, near = 0.95f;   /* the eye's height over the picture's lower edge */
	fz_solid(FZ_FALCON, 0.0f, -0.72f, 0.021f, 0.0f, FZ_HERO);
	fz_line(-1.28f, hz, 1.28f, hz, FZ_BACK);
	for (int s = -1; s <= 1; s += 2) {
		const float e = (float)s;
		fz_line(e * 0.02f, hz, e * 1.05f, hz - 0.68f, FZ_FIELD);
		for (int i = 0; i < 9; i++) {
			const float d = 1.4f + 0.8f * ((float)i - (float)(frame % 16u) / 16.0f);
			if (d > 1.35f) fz_ellipse(e * 1.60f / d, hz - near / d, 0.09f / d, 0.05f / d, 0xFF, d < 4.0f ? FZ_FIELD : FZ_BACK);
		}
	}
}

/* A course's name on black, the flight down to it, and PRACTICE's choice: its map, large */
static void course(const struct fz_track *t, const struct fz_race *r, const uint8_t *ram, bool wide)
{
	static char name[24];   /* gone before the flight ends */
	static uint8_t of = 255;
	struct word w[8];
	const int n = words(w, COUNT(w), ram, 0, 128);
	if (of != ram[0x53]) { of = ram[0x53]; name[0] = 0; }
	for (int i = 0; i < n; i++) if (w[i].n > 4 && w[i].s[1] == '.') strcpy(name, w[i].s);
	text(name, 0.0f, 0.80f, 0.14f, FZ_OTHERS);
	const bool choice = ram[0x55] == COURSE;
	fz_map(t, r, -0.70f, wide ? 2.2f : 1.7f, 1.32f, FZ_FIELD);
	if (choice) text("PUSH SELECT", 0.0f, -0.87f, 0.09f, FZ_BACK);
}

/* The times, the places, TRY AGAIN: the game's words where it has them */
static void results(const uint8_t *ram, unsigned frame)
{
	struct word w[24];
	const int n = words(w, COUNT(w), ram, 0, 128);
	const uint8_t *q = ram + 0x200;
#define UP(y) ((116.0f - (y)) * 0.0085f)
	for (int i = 0; i < n; i++) text_l(w[i].s, across(w[i].x), UP(w[i].y), H, strpbrk(w[i].s, "'\"") ? FZ_OTHERS : FZ_FIELD);
	if (q[2] == 0x73 && q[3] & 1 && q[1] < 0xE0) arrow(across((float)q[0]), UP((float)q[1] + 4.0f), 0.09f);
#undef UP
	turning(chosen[ram[0x52] & 3], -0.92f, -0.42f, 0.0135f, frame, FZ_HERO);
}

int fz_picture(const struct fz_track *t, const uint8_t *ram, const uint16_t *color, unsigned frame, bool wide, struct fz_shape *out, int max)
{
	static struct fz_race r;
	const int step = ram[0x55], car = step == CAR || step == SHEET ? ram[0x5A] & 3 : chosen[ram[0x52] & 3];
	fz_begin(wide, out, max);
	switch (ram[0x54]) {
	case TITLE:
		title(ram, frame);
		break;
	case RACE:
		fz_race(&r, ram, color);
		if (step < 2) { course(t, &r, ram, wide); break; }
		race_words(ram, wide);
		fz_view(t, &r, wide);
		if (r.lost) for (int i = 0; i < 6; i++) {   /* smoke over the wreck, below the horizon */
			const float p = (float)i + (float)(frame % 40u) / 40.0f;
			fz_ellipse(0.75f + 0.03f * sinf(1.7f * p), 0.20f + 0.04f * p, 0.02f + 0.008f * p, 0.025f, 0xFF, FZ_BACK);
		}
		break;
	case RESULTS:
		results(ram, frame);
		break;
	default:
		cars(car, frame);
		if (step == LEAGUE || step == CLASS) league(ram);
		else if (step == RIVAL) rival(ram, frame);
		else data(car, step == SHEET ? ram[0xF0] >> 1 & 1 : -1);
	}
	return fz_count();
}
