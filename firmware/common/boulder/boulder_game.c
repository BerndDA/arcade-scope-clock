/* See boulder_game.h */
#include "boulder_game.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "boulder_mem.h"

#define IDLE_FRAMES 3000     /* a minute without a button */
#define DEMO_FRAMES 12000

#define EDGE_Y 0.94f         /* the cave above and below it is cut: the text's place */
#define GRAINS_TO 540        /* orbits, of the 625 a picture may have */

/* On a scope the view is its whole screen, not round: so large that the texts above and below still fit (with the drift) */
#define SCOPE_GAIN 0.70f

/* A tile's size in picture units: 17, 12 or 9 of them across the round screen, 18, 14 or 10 across a scope's */
static const float zooms[] = {0.155f, 0.21f, 0.29f};
#define ZOOMS ((int)(sizeof zooms / sizeof zooms[0]))
static int zoom;             /* kept from game to game */
static float size = 0.155f;  /* on its way to that */
static bool directed;        /* the demo: its zoom changes by itself */
#define SHOT_FIRST 260       /* frames: the cave is there and he steps out */
#define SHOT_FRAMES 300      /* 6 s each */

static uint8_t *mem;
static uint32_t frame;
static int still, shown;     /* frames without a button; frames since the start */
static bool cave;            /* one is in memory */
static int cave_age;         /* frames since it is */
static float view = SCOPE_TUBE_R;    /* how far it is seen to each side: the round screen, or a scope's */
static float cam_x, cam_y;   /* the view's middle, in tiles */
static float man_x, man_y;   /* Rockford, gliding */
static bool man, man_moves;
static float man_face;       /* 1: to the right, -1 */
static int quiet;            /* frames without a change in the cave */
static uint16_t text;        /* where the line above the cave is */
static int giving;           /* frames RUN/STOP is still held for him */
static int since, period;    /* frames since the game's last round of moves; between two */

bool boulder_game_start(const struct c64_state *st)
{
	mem = c64_reset();
	memcpy(mem, st + 1, 65536);
	still = shown = cave_age = quiet = since = giving = 0;
	period = 8;
	text = 0;
	cave = man = man_moves = false;
	man_face = 1.0f;
	cam_x = cam_y = 0.0f;
	c64_on_line(NULL);
	c64_game_port_1();
	return c64_game_start(st);
}

int boulder_game_zoom(void) { return zoom = (zoom + 1) % ZOOMS; }
bool boulder_game_idle(void) { return still >= IDLE_FRAMES; }
bool boulder_game_demo_over(void) { return shown >= DEMO_FRAMES; }
uint8_t *boulder_game_ram(void) { return mem; }

/* The kinds of tile the picture knows; a tile moved in this round already is what it was */
static uint8_t kind(uint8_t c)
{
	if (c >= BD_FIREFLY && c < BD_BOULDER) return BD_FIREFLY;
	if (c >= BD_BOULDER && c < BD_DIAMOND) return BD_BOULDER;
	if (c >= BD_DIAMOND && c < BD_DIAMOND + 4) return BD_DIAMOND;
	if (c >= BD_BUTTERFLY && c < BD_BUTTERFLY + 8) return BD_BUTTERFLY;
	if (c == BD_ROCKFORD + 1) return BD_ROCKFORD;
	if (c == BD_AMOEBA + 1) return BD_AMOEBA;
	return c;
}
static bool glides(uint8_t k) { return k == BD_FIREFLY || k == BD_BOULDER || k == BD_DIAMOND || k == BD_BUTTERFLY || k == BD_ROCKFORD; }

/* The way back to where a tile came from; a move's byte: this in bits 6 and 7, the frames it still takes below */
static const int8_t back_x[4] = {0, -1, 1, 0}, back_y[4] = {-1, 0, 0, 1};

/* What has changed in the cave: a thing that is new here and gone from beside is on its way */
static void watch(void)
{
	const uint8_t *now = mem + BD_CAVE;
	uint8_t *was = mem + BD_OURS_WAS, *move = mem + BD_OURS_MOVE;
	bool changed = false;

	if (since < 100) since++;
	for (int i = BD_W; i < BD_W * (BD_H - 1); i++) {
		if (move[i] & 63) move[i]--;
		if (now[i] == was[i]) continue;
		const uint8_t k = kind(now[i]);

		if (k == kind(was[i])) continue;
		changed = true;
		move[i] = 0;
		if (!glides(k)) continue;
		for (int d = 0; d < 4; d++) {
			const int from = i + back_x[d] + BD_W * back_y[d];

			if (kind(was[from]) != k || kind(now[from]) == k) continue;
			move[i] = (uint8_t)(d << 6 | period);
			if (k == BD_ROCKFORD && back_x[d]) man_face = (float)-back_x[d];
			break;
		}
	}
	/* A round takes a frame or two, then the game waits: the frames from round to round are what a step may take */
	if (changed && quiet >= 3) {
		if (since >= 5 && since <= 20) period = since;
		since = 0;
	}
	quiet = changed ? 0 : quiet + 1;
	memcpy(was, now, BD_W * BD_H);
}

/* Where a tile is seen: its middle, in tiles from the cave's corner */
static void place(int i, float *x, float *y)
{
	const uint8_t m = mem[BD_OURS_MOVE + i];
	const float left = (float)(m & 63) / (float)period;

	*x = (float)(i % BD_W) + 0.5f + (float)back_x[m >> 6] * (left < 1.0f ? left : 1.0f);
	*y = (float)(i / BD_W) + 0.5f + (float)back_y[m >> 6] * (left < 1.0f ? left : 1.0f);
}

static float toward(float at, float to, float slack, float lo, float hi)
{
	const float d = to - at;

	if (d > slack) at += 0.14f * (d - slack);
	if (d < -slack) at += 0.14f * (d + slack);
	return at < lo ? lo : at > hi ? hi : at;
}

/* The demo's camera: all of it while the cave comes, then near him and further off in turn; far again without him */
static int director(void)
{
	static const uint8_t shots[] = {2, 1, 2, 0, 1, 2, 0};

	if (cave_age < SHOT_FIRST || !man) return 0;
	return shots[(cave_age - SHOT_FIRST) / SHOT_FRAMES % (int)sizeof shots];
}

static void look(bool jump)
{
	const float slack = directed ? 0.3f : 1.0f;   /* the demo keeps him in the middle */

	size += (directed ? 0.04f : 0.12f) * (zooms[directed ? director() : zoom] - size);

	/* The view's middle stays so far from the cave's edge that little of what is outside shows; and Rockford so near it */
	const bool wide = view > SCOPE_TUBE_R;       /* (the round edge leaves less of the outside to be seen) */
	const float half = view / size, min_x = half - (wide ? 0.4f : 1.4f), min_y = EDGE_Y / size - 0.45f;
	int at = -1;

	for (int i = 0; i < BD_W * BD_H && at < 0; i++) {
		const uint8_t c = mem[BD_CAVE + i];

		if (kind(c) == BD_ROCKFORD || (c >= BD_HATCH && c <= BD_HATCH_END)) at = i;
	}
	man = at >= 0;
	if (man) {
		const float x = man_x, y = man_y;

		place(at, &man_x, &man_y);
		man_moves = mem[BD_OURS_MOVE + at] & 63 || fabsf(man_x - x) + fabsf(man_y - y) > 0.01f;
	}
	cam_x = toward(jump && man ? man_x : cam_x, man_x, 0.24f * half * slack, min_x, (float)BD_W - min_x);
	cam_y = toward(jump && man ? man_y : cam_y, man_y, 0.14f * half * slack, min_y, (float)BD_H - min_y);
}

static bool run(bool left, bool right, bool up, bool down, bool grab, bool give_up)
{
	frame++;
	shown++;
	still = left || right || up || down || grab || give_up ? 0 : still + 1;
	if (give_up && cave) giving = 25;
	if (giving) {                 /* (its interrupt forgets the keys while the joystick is pressed) */
		giving--;
		mem[BD_KEY] = BD_KEY_RUN_STOP;
		left = right = up = down = grab = false;
	}
	if (!cave) giving = 0;
	if (!c64_game_frame((uint8_t)(left * C64_LEFT | right * C64_RIGHT | up * C64_UP | down * C64_DOWN | grab * C64_FIRE))) return false;

	/* (while a cave comes the pointer is used for its colours, and the line stays) */
	const uint16_t at = (uint16_t)(mem[BD_LINE] | mem[BD_LINE + 1] << 8);
	if ((at >= 0x9800 && at < 0x9880) || (at >= 0x6f00 && at < 0x7000)) text = at;
	if (mem[BD_TITLE]) text = 0;

	const bool was = cave;

	cave = boulder_in_cave(mem);
	if (!cave) {
		cave_age = 0;
		return true;
	}
	if (!was) {                   /* a new one: nothing in it has moved */
		memcpy(mem + BD_OURS_WAS, mem + BD_CAVE, BD_W * BD_H);
		memset(mem + BD_OURS_MOVE, 0, BD_W * BD_H);
		man_x = man_y = 0.0f;
	}
	watch();
	look(!cave_age || !man);
	cave_age++;
	return true;
}

bool boulder_game_play(bool left, bool right, bool up, bool down, bool grab, bool give_up)
{
	directed = false;
	return run(left, right, up, down, grab, give_up);
}

bool boulder_game_demo(void)
{
	directed = true;
	return run(false, false, false, false, false, false);
}

/* ---------------------------------------------------------------- the picture */

enum { ALL = 0xff };
#define DIM 1.0f
#define LIT 2.0f
#define MAN 3.0f

static float reach;          /* no centre can be further out (+-2.5 V): on the DG7-32 that is before the screen's edge */

static float px(float x) { return (x - cam_x) * size; }
static float py(float y) { return (cam_y - y) * size; }

/* In tiles, cut above and below at the text's place */
static void stroke(struct scope_dl *dl, float x1, float y1, float x2, float y2)
{
	float ax = px(x1), ay = py(y1), bx = px(x2), by = py(y2);

	if ((ay > EDGE_Y && by > EDGE_Y) || (ay < -EDGE_Y && by < -EDGE_Y)) return;
	for (int s = -1; s <= 1; s += 2) {
		const float e = EDGE_Y * (float)s;

		if ((ay - e) * (float)s > 0.0f) { ax += (bx - ax) * (e - ay) / (by - ay); ay = e; }
		else if ((by - e) * (float)s > 0.0f) { bx += (ax - bx) * (e - by) / (ay - by); by = e; }
	}
	if (fabsf(0.5f * (ax + bx)) <= reach) scope_line(dl, ax, ay, bx, by);
}
static void arc(struct scope_dl *dl, float x, float y, float rx, float ry, uint8_t mask)
{
	if (fabsf(py(y)) <= EDGE_Y - 0.3f * size && fabsf(px(x)) <= reach) scope_ellipse(dl, px(x), py(y), rx * size, ry * size, mask);
}

static void a_boulder(struct scope_dl *dl, float x, float y)
{
	dl->bright = LIT;
	arc(dl, x, y, 0.44f, 0.44f, ALL);
	dl->bright = DIM;
	arc(dl, x, y, 0.27f, 0.27f, 0x06);   /* the light on it */
}

static void a_diamond(struct scope_dl *dl, float x, float y, int i)
{
	const float glint = 0.22f * sinf((float)((frame + (uint32_t)i * 23u) % 60) * (SCOPE_TAU / 60.0f));

	dl->bright = LIT;
	stroke(dl, x - 0.44f, y, x, y - 0.44f);
	stroke(dl, x, y - 0.44f, x + 0.44f, y);
	stroke(dl, x + 0.44f, y, x, y + 0.44f);
	stroke(dl, x, y + 0.44f, x - 0.44f, y);
	dl->bright = DIM;
	stroke(dl, x + glint, y - 0.22f, x + glint, y + 0.22f);
}

static void box(struct scope_dl *dl, float x, float y, float r)
{
	stroke(dl, x - r, y - r, x + r, y - r);
	stroke(dl, x + r, y - r, x + r, y + r);
	stroke(dl, x + r, y + r, x - r, y + r);
	stroke(dl, x - r, y + r, x - r, y - r);
}

/* Square, its light running outwards */
static void a_firefly(struct scope_dl *dl, float x, float y)
{
	dl->bright = LIT;
	box(dl, x, y, 0.42f);
	box(dl, x, y, 0.08f + 0.26f * (float)(frame % 16) / 16.0f);
}

static void a_butterfly(struct scope_dl *dl, float x, float y)
{
	const float w = 0.2f + 0.24f * fabsf(sinf((float)(frame % 32) * (SCOPE_TAU / 32.0f)));

	dl->bright = LIT;
	stroke(dl, x, y - 0.3f, x, y + 0.3f);
	for (int s = -1; s <= 1; s += 2) {
		const float e = x + w * (float)s;

		stroke(dl, x, y - 0.05f, e, y - 0.42f);
		stroke(dl, e, y - 0.42f, e, y + 0.42f);
		stroke(dl, e, y + 0.42f, x, y + 0.05f);
	}
}

static void a_bang(struct scope_dl *dl, float x, float y, int i)
{
	const float r = 0.2f + 0.3f * (float)((frame + (uint32_t)i * 5u) % 9) / 9.0f, a = (float)(i % 7) * 0.4f;

	dl->bright = LIT;
	for (int k = 0; k < 2; k++) {
		const float c = r * cosf(a + 1.57f * (float)k), s = r * sinf(a + 1.57f * (float)k);

		stroke(dl, x - c, y - s, x + c, y + s);
	}
}

/* Rockford: a big head with eyes that blink, arms and legs; standing he taps his foot now and then */
static void a_man(struct scope_dl *dl, float x, float y)
{
	const float f = man_moves ? man_face : 0.0f;
	const float step = man_moves ? 0.2f * sinf((float)(frame % 12) * (SCOPE_TAU / 12.0f)) : 0.0f;
	const bool taps = !man_moves && frame % 300 > 200 && frame % 16 < 8, blinks = frame % 120 < 6;

	dl->bright = MAN;
	arc(dl, x, y - 0.2f, 0.27f, 0.23f, ALL);
	for (int s = -1; s <= 1; s += 2) {
		const float e = x + 0.11f * (float)s + 0.08f * f;

		if (blinks) stroke(dl, e - 0.05f, y - 0.2f, e + 0.05f, y - 0.2f);
		else arc(dl, e, y - 0.21f, 0.05f, 0.07f, ALL);
		stroke(dl, x, y + 0.06f, x + 0.28f * (float)s, y + 0.12f - step * (float)s);          /* arms */
		const float foot = x + 0.15f * (float)s + step * (float)s;
		stroke(dl, x, y + 0.24f, foot, y + 0.46f - (taps && s > 0 ? 0.08f : 0.0f));            /* legs */
	}
	stroke(dl, x, y + 0.03f, x, y + 0.24f);
}

/* The door he comes through */
static void a_hatch(struct scope_dl *dl, float x, float y)
{
	dl->bright = LIT;
	box(dl, x, y, 0.44f - 0.3f * (float)(frame % 20) / 20.0f);
}

static uint8_t tile(int x, int y) { return x < 0 || y < 0 || x >= BD_W || y >= BD_H ? BD_STEEL : kind(mem[BD_CAVE + BD_W * y + x]); }
static bool rock(uint8_t k) { return k == BD_STEEL || k == BD_HIDDEN_EXIT; }   /* (the hidden exit looks like the wall) */
static bool brick(uint8_t k) { return k == BD_BRICK || k == BD_MAGIC; }

/* An edge between two tiles: earth against a tunnel, a wall against anything else. What lies in the earth has none.
   0: none, 1: earth's, 2: a wall's */
static int edge(uint8_t a, uint8_t b)
{
	if (rock(a) != rock(b) || brick(a) != brick(b)) return 2;
	if ((a == BD_EARTH) == (b == BD_EARTH)) return 0;
	const uint8_t o = a == BD_EARTH ? b : a;

	return o == BD_SPACE || o == BD_ROCKFORD || o == BD_FIREFLY || o == BD_BUTTERFLY || o == BD_AMOEBA ? 1 : 0;
}

/* Each run of edges one stroke; upright: between columns. a: along the line, b: across */
static void edges(struct scope_dl *dl, bool upright, int a0, int a1, int b0, int b1)
{
	for (int b = b0; b <= b1; b++) {
		int from = 0, what = 0;

		for (int a = a0; a <= a1 + 1; a++) {
			const int e = a > a1 ? 0 : upright ? edge(tile(b - 1, a), tile(b, a)) : edge(tile(a, b - 1), tile(a, b));

			if (e == what) continue;
			if (what) {
				dl->bright = what == 2 ? LIT : 1.4f;
				if (upright) stroke(dl, (float)b, (float)from, (float)b, (float)a);
				else stroke(dl, (float)from, (float)b, (float)a, (float)b);
			}
			what = e;
			from = a;
		}
	}
}

static void a_cave(struct scope_dl *dl)
{
	const float half = view / size, high = EDGE_Y / size;
	int x0 = (int)floorf(cam_x - half), x1 = (int)(cam_x + half), y0 = (int)floorf(cam_y - high), y1 = (int)(cam_y + high);

	if (x0 < 0) x0 = 0;
	if (y0 < 0) y0 = 0;
	if (x1 > BD_W - 1) x1 = BD_W - 1;
	if (y1 > BD_H - 1) y1 = BD_H - 1;

	edges(dl, false, x0, x1, y0 ? y0 : 1, y1 < BD_H - 1 ? y1 + 1 : BD_H - 1);
	edges(dl, true, y0, y1, x0 ? x0 : 1, x1 < BD_W - 1 ? x1 + 1 : BD_W - 1);
	for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
		const int i = BD_W * y + x;
		const uint8_t c = mem[BD_CAVE + i], k = kind(c);
		const float cx = (float)x + 0.5f, cy = (float)y + 0.5f;
		float mx, my;

		if (view <= SCOPE_TUBE_R && px(cx) * px(cx) + py(cy) * py(cy) > (SCOPE_TUBE_R + 0.5f * size) * (SCOPE_TUBE_R + 0.5f * size)) continue;
		if (cave_age < 200 && (i * 37) % 101 > cave_age / 2) continue;   /* a new cave comes bit by bit */
		place(i, &mx, &my);
		switch (k) {
		case BD_BRICK: case BD_MAGIC:
			dl->bright = DIM;
			stroke(dl, (float)x, cy, (float)x + 1.0f, cy);
			stroke(dl, cx, (float)y, cx, cy);
			break;
		case BD_STEEL: case BD_HIDDEN_EXIT:
			dl->bright = DIM;
			stroke(dl, cx - 0.2f, cy + 0.2f, cx + 0.2f, cy - 0.2f);
			break;
		case BD_EXIT:
			dl->bright = LIT;
			box(dl, cx, cy, 0.44f);
			if (frame % 20 < 12) box(dl, cx, cy, 0.22f);
			break;
		case BD_BOULDER: a_boulder(dl, mx, my); break;
		case BD_DIAMOND: a_diamond(dl, mx, my, i); break;
		case BD_FIREFLY: a_firefly(dl, mx, my); break;
		case BD_BUTTERFLY: a_butterfly(dl, mx, my); break;
		case BD_ROCKFORD: a_man(dl, mx, my); break;
		case BD_AMOEBA: {
			const float t = (float)((frame + (uint32_t)i * 17u) % 64) * (SCOPE_TAU / 64.0f);

			dl->bright = DIM;
			arc(dl, cx, cy, 0.4f + 0.1f * sinf(t), 0.4f - 0.1f * sinf(t), ALL);
			break;
		}
		default:
			if (c >= BD_BANG && c <= BD_BANG_END) a_bang(dl, cx, cy, i);
			else if (c >= BD_HATCH && c <= BD_HATCH_END) a_hatch(dl, cx, cy);
		}
	}
	/* The earth: a grain in every other tile, unless the picture is full (a lot of diamonds) */
	dl->bright = DIM;
	for (int y = y0, room = GRAINS_TO - scope_dl_orbits(dl); y <= y1; y++) for (int x = x0 + (x0 + y) % 2; x <= x1 && room > 0; x += 2) {
		if (mem[BD_CAVE + BD_W * y + x] != BD_EARTH) continue;
		stroke(dl, (float)x + 0.4f, (float)y + 0.6f, (float)x + 0.6f, (float)y + 0.6f);
		room--;
	}
}

/* The game's line of text above the cave; true: it is the one with the diamonds, the time and the score */
static bool line(char *s)
{
	int n = 0;

	for (unsigned i = 0; i < 20 && text; i++) {
		const uint8_t c = mem[text + i];

		s[n] = c == 0x0d ? ',' : c > 0 && c < 0x3b && c != 0x20 ? (char)(c + 0x20) : ' ';   /* (its comma is where ASCII has -) */
		if (s[n] != ' ' || (n && s[n - 1] != ' ')) n++;
	}
	while (n && s[n - 1] == ' ') n--;
	s[n] = 0;
	return text && mem[text + 3] == BD_CH_DIAMOND;
}

static void a_title(struct scope_dl *dl, bool demo, const char *press)
{
	char s[32];

	const float was = size;

	size = zooms[0];
	cam_x = cam_y = 0.0f;
	scope_text(dl, "BOULDER", 0.0f, 0.62f, 0.26f);
	scope_text(dl, "DASH", 0.0f, 0.22f, 0.26f);
	for (int k = -1; k <= 1; k += 2) {
		a_boulder(dl, 5.0f * (float)k, -1.7f);
		a_diamond(dl, 6.4f * (float)k, -1.5f, k + 1);
	}
	if (!demo) {
		snprintf(s, sizeof s, "CAVE %c   LEVEL %c", 'A' + (mem[BD_CAVE_NO] - 1) % 16, '1' + mem[BD_LEVEL] % 5);
		dl->bright = 1.0f;
		scope_text(dl, s, 0.0f, -0.22f, 0.11f);
	}
	dl->bright = 1.0f;
	scope_text(dl, press, 0.0f, -0.52f, 0.09f);
	size = was;
}

void boulder_game_draw(struct scope_dl *dl, bool demo, const char *press)
{
	char s[24], t[32];

	const bool scope = !(dl->round_r > 0.0f);

	if (scope) scope_dl_gain(dl, SCOPE_GAIN, SCOPE_GAIN);
	reach = dl->gain_x > 0.0f ? 1.0f / dl->gain_x : 1.0f;
	view = scope ? reach : SCOPE_TUBE_R;    /* (the camera's from the next frame on) */
	if (mem[BD_TITLE]) { a_title(dl, demo, press); return; }

	const bool numbers = line(s);

	if (cave) a_cave(dl);
	dl->bright = 1.0f;
	if (numbers) {
		const uint8_t *c = mem + text;
#define CH(i) ((char)(c[i] + 0x20))
		/* what he has and needs; when that is enough, the way out is open */
		if (c[1] == BD_CH_DIAMOND) snprintf(t, sizeof t, "%c%c EXIT  %c%c%c", CH(7), CH(8), CH(10), CH(11), CH(12));
		else snprintf(t, sizeof t, "%c%c/%c%c  %c%c%c", CH(7), CH(8), CH(1), CH(2), CH(10), CH(11), CH(12));
		scope_text(dl, t, 0.0f, 1.05f, 0.08f);
		snprintf(t, sizeof t, "%.6s", demo ? "" : (char[]){CH(14), CH(15), CH(16), CH(17), CH(18), CH(19), 0});
#undef CH
	} else {
		scope_text(dl, s, 0.0f, cave ? 1.05f : 0.0f, cave ? 0.075f : 0.1f);
		t[0] = 0;
	}
	scope_text(dl, demo ? press : t, 0.0f, -1.05f, 0.08f);
}
