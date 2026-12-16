/* See bubble_game.h */
#include "bubble_game.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "bubble_mem.h"

#define CARD_FRAMES 200      /* LEVEL 1 DONE, GAME OVER */
#define IDLE_FRAMES 3000     /* a minute without a button */
#define DEMO_FRAMES 6000

#define SCALE 0.0085f        /* picture units per C64 pixel: the level's corners touch the round screen's edge */
#define MID_X 128.0f         /* the level's middle: between its walls, 16 and 240 */
#define MID_Y 100.0f
#define WALL_L 16.0f
#define WALL_R 240.0f

static const struct c64_state *from;
static const uint8_t *mem;
static uint32_t frame;
static int still, shown;      /* frames without a button; frames since the start */
static int card;              /* frames it still shows */
static bool won;
static int cleared, lost;
static bool air[2];           /* the players: off the ground */
static uint8_t was_y[2];
static char score[8];

static bool begin(void)
{
	uint8_t *ram = c64_reset();

	mem = ram;
	memcpy(ram, from + 1, 65536);
	memset(air, 0, sizeof air);
	memcpy(was_y, ram + BB_Y, sizeof was_y);
	return c64_game_start(from);
}

bool bubble_game_start(const struct c64_state *st)
{
	from = st;
	card = still = shown = cleared = lost = 0;
	c64_on_line(NULL);
	return begin();
}

bool bubble_game_idle(void) { return still >= IDLE_FRAMES; }
bool bubble_game_demo_over(void) { return shown >= DEMO_FRAMES && !card; }
int bubble_game_cleared(void) { return cleared; }
int bubble_game_lost(void) { return lost; }

int bubble_game_monsters(void)
{
	int n = 0;

	for (int i = BB_MONSTER; i < BB_PLAYER + BB_FIGURES; i++) n += mem[i] == BB_ALIVE_MONSTER;
	for (int i = 0; i < BB_BUBBLES; i++) n += mem[BB_BUBBLE + i] >= BB_CAUGHT && mem[BB_BUBBLE + i] < BB_BURSTS;
	return n;
}

static void keep_score(void)
{
	for (int i = 0; i < 3; i++) {   /* two digits a byte, and a 0 behind them */
		score[2 * i] = (char)('0' + (mem[BB_SCORE + i] >> 4) % 10);
		score[2 * i + 1] = (char)('0' + (mem[BB_SCORE + i] & 15) % 10);
	}
	score[6] = '0';
	score[7] = 0;
}

static bool run(uint8_t joystick)
{
	frame++;
	shown++;
	if (card) {
		if (--card) return true;   /* the C64 waits, silent */
		return begin();
	}
	if (!c64_game_frame(joystick)) return false;

	/* Only level 1: at its end, or after the last life, from the start */
	won = mem[BB_LEVEL] == 1;
	if (won || mem[BB_LEVEL] > 1 || (!mem[BB_PLAYER] && !mem[BB_PLAYER + 1])) {
		if (won) cleared++;
		else lost++;
		card = CARD_FRAMES;
		for (uint8_t r = 0; r < 3; r++) sid_out((uint8_t)(4 + 7 * r), 0, 0);   /* no note hangs */
		sid_out(0x18, 0, 0);
		return true;
	}
	keep_score();
	for (int i = 0; i < 2; i++) {
		air[i] = mem[BB_Y + i] != was_y[i];
		was_y[i] = mem[BB_Y + i];
	}
	return true;
}

bool bubble_game_play(bool left, bool right, bool jump, bool fire)
{
	still = left || right || jump || fire ? 0 : still + 1;
	return run((uint8_t)(left * C64_LEFT | right * C64_RIGHT | jump * C64_UP | fire * C64_FIRE));
}

/* The demo's player: after the nearest monster, or the bubble it is in, blowing as he goes; jumps when it is
   higher; and whims, or he would stand below a platform for good */
static uint8_t player(uint32_t random)
{
	static uint8_t way = C64_RIGHT;
	static int whim;
	const int x = mem[BB_X], y = mem[BB_Y];
	int best = 9999, tx = x, ty = y;

	for (int i = 2; i < BB_FIGURES; i++) {
		const int dx = mem[BB_X + i] - x, dy = mem[BB_Y + i] - y, d = (dx < 0 ? -dx : dx) + 2 * (dy < 0 ? -dy : dy);

		if (mem[BB_PLAYER + i] == BB_ALIVE_MONSTER && d < best) { best = d; tx = x + dx; ty = y + dy; }
	}
	for (int i = 0; i < BB_BUBBLES; i++) {
		const uint8_t what = mem[BB_BUBBLE + i];
		const int dx = mem[BB_BUBBLE_X + i] - x, dy = mem[BB_BUBBLE_Y + i] - y, d = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);

		if (what >= BB_CAUGHT && what < BB_BURSTS && d < best) { best = d; tx = x + dx; ty = y + dy; }
	}
	if (whim > 0) whim--;
	else if (random % 150 == 0) { whim = 20 + (int)(random >> 8) % 40; way ^= C64_LEFT | C64_RIGHT; }
	else if (frame % 16 == 0) way = tx > x ? C64_RIGHT : C64_LEFT;
	return (uint8_t)(way | (ty < y - 8 && frame % 40 < 20 ? C64_UP : 0) | (frame % 10 < 5 ? C64_FIRE : 0));
}

bool bubble_game_demo(uint32_t random) { return run(card ? 0 : player(random)); }

/* ---------------------------------------------------------------- the picture */

static float px(float x) { return (x - MID_X) * SCALE; }
static float py(float y) { return (MID_Y - y) * SCALE; }
static void stroke(struct scope_dl *dl, float x1, float y1, float x2, float y2) { scope_line(dl, px(x1), py(y1), px(x2), py(y2)); }

static bool stone(int x, int y)
{
	return x >= 2 && x < 30 && y >= 0 && y < 25 && mem[BB_MAP + 40 * y + x] == BB_STONE;
}

/* The platforms: each run of stones a stroke on top, its thickness dim. Standing ones, of other levels, the same on
   their side. The level's floor and ceiling join the walls */
static void level(struct scope_dl *dl, float bright)
{
	for (int y = 0; y < 25; y++) {
		for (int x = 2; x < 30; x++) {
			if (!stone(x, y) || stone(x - 1, y)) continue;
			int end = x;

			while (stone(end, y)) end++;
			const bool alone = end == x + 1;

			if (alone && (stone(x, y - 1) || stone(x, y + 1))) continue;   /* part of a standing one */
			const float a = 8.0f * (float)x, b = 8.0f * (float)end, top = y == 0 ? 4.0f : 8.0f * (float)y;

			dl->bright = bright;
			stroke(dl, a, top, b, top);
			if (y == 0 || y == 24) continue;
			dl->bright = 1.0f;
			stroke(dl, a, top + 7.0f, b, top + 7.0f);
			for (int k = x + 2; k < end; k += 3) stroke(dl, 8.0f * (float)k, top, 8.0f * (float)k - 3.0f, top + 7.0f);   /* its planks */
		}
	}
	dl->bright = bright;
	for (int x = 2; x < 30; x++) for (int y = 1; y < 24; y++) {
		if (!stone(x, y) || stone(x, y - 1)) continue;
		int end = y;

		while (stone(x, end)) end++;
		if (end - y > 1) stroke(dl, 8.0f * (float)x + 4.0f, 8.0f * (float)y, 8.0f * (float)x + 4.0f, 8.0f * (float)end);
	}
	stroke(dl, WALL_L, 4.0f, WALL_L, 192.0f);
	stroke(dl, WALL_R, 4.0f, WALL_R, 192.0f);
}

static void arc(struct scope_dl *dl, float x, float y, float rx, float ry, uint8_t mask)
{
	scope_ellipse(dl, px(x), py(y), rx * SCALE, ry * SCALE, mask);
}

#define TOP_HALF 0x0f
#define LOW_HALF 0xf0

static void cross(struct scope_dl *dl, float x, float y, float r)
{
	stroke(dl, x - r, y - r, x + r, y + r);
	stroke(dl, x - r, y + r, x + r, y - r);
}

/* Fizz, the player: a slim little dragon with a long neck, a round head with a blunt muzzle, one horn swept back, a
   bat's wing and an arrow at the tail's end. The legs step as far as it goes, the mouth opens while it blows, in the
   air the wing beats */
static void fizz(struct scope_dl *dl, float x, float feet, bool left, bool blows, bool in_air)
{
	const float d = left ? -1.0f : 1.0f, step = in_air ? -1.5f : 1.8f * sinf(x / 2.5f);
	const float t = (float)(frame % 50) * (SCOPE_TAU / 50.0f);
	const float beat = in_air ? 4.0f * sinf(5.0f * t) : 0.7f * sinf(t), wag = 1.2f * sinf(2.0f * t);
	const float hx = x + 5.5f * d, hy = feet - 15.5f;   /* the head's middle */

	arc(dl, x - 1.0f * d, feet - 5.5f, 5.5f, 3.8f, 0xff);
	stroke(dl, x + 2.0f * d, feet - 2.5f, x + (2.0f + step) * d, feet);
	stroke(dl, x - 4.0f * d, feet - 2.5f, x - (4.0f + step) * d, feet);
	/* neck */
	stroke(dl, x + 0.8f * d, feet - 8.8f, x + 2.8f * d, feet - 13.8f);
	stroke(dl, x + 4.2f * d, feet - 6.5f, x + 5.2f * d, feet - 12.5f);
	/* head, eye, horn; the muzzle: closed a round nose, open two jaws */
	arc(dl, hx, hy, 3.4f, 3.0f, 0xff);
	arc(dl, hx + 0.8f * d, hy - 0.7f, 0.8f, 1.1f, 0xff);
	stroke(dl, hx - 1.5f * d, hy - 2.7f, hx - 5.5f * d, hy - 5.0f);
	if (blows) {
		stroke(dl, hx + 2.6f * d, hy - 1.9f, hx + 7.0f * d, hy - 2.8f);
		stroke(dl, hx + 7.0f * d, hy - 2.8f, hx + 3.4f * d, hy + 0.3f);
		stroke(dl, hx + 3.4f * d, hy + 0.3f, hx + 6.5f * d, hy + 3.0f);
		stroke(dl, hx + 6.5f * d, hy + 3.0f, hx + 1.8f * d, hy + 2.5f);
	} else {
		arc(dl, hx + 3.2f * d, hy + 0.9f, 2.9f, 1.8f, left ? 0xc3 : 0x3c);
	}
	/* wing: its front edge, and two scallops back to the body */
	const float wx = x - 7.0f * d, wy = feet - 15.5f - beat;

	stroke(dl, x - 0.5f * d, feet - 9.2f, wx, wy);
	stroke(dl, wx, wy, x - 5.3f * d, feet - 11.5f - 0.5f * beat);
	stroke(dl, x - 5.3f * d, feet - 11.5f - 0.5f * beat, x - 7.5f * d, feet - 10.5f - 0.3f * beat);
	stroke(dl, x - 7.5f * d, feet - 10.5f - 0.3f * beat, x - 4.5f * d, feet - 8.5f);
	/* tail: down, then up to the arrow */
	const float tx = x - 12.0f * d, ty = feet - 5.5f - wag;

	stroke(dl, x - 6.2f * d, feet - 4.5f, x - 9.5f * d, feet - 2.0f);
	stroke(dl, x - 9.5f * d, feet - 2.0f, tx, ty);
	stroke(dl, tx - 1.8f * d, ty + 0.8f, tx - 0.8f * d, ty - 2.8f);
	stroke(dl, tx - 0.8f * d, ty - 2.8f, tx + 2.0f * d, ty + 0.4f);
	stroke(dl, tx + 2.0f * d, ty + 0.4f, tx - 1.8f * d, ty + 0.8f);
}

/* Hit: it curls up and tumbles, the tail's end sticking out */
static void fizz_hit(struct scope_dl *dl, float x, float feet, float t)
{
	const float y = feet - 8.0f, c = cosf(t), s = sinf(t);

	arc(dl, x, y, 7.0f, 7.0f, 0xff);
	arc(dl, x, y, 4.0f, 4.0f, (uint8_t)(0x3f << (frame / 3 % 8) | 0x3f >> (8 - frame / 3 % 8)));
	stroke(dl, x + 7.0f * c, y + 7.0f * s, x + 11.0f * c - 2.0f * s, y + 11.0f * s + 2.0f * c);
	cross(dl, x - 1.0f * c, y - 1.0f * s, 1.6f);
}

/* A Jelly, the monster: a bell with one eye that looks where it goes, on three waving tentacles. x, y: the middle of
   its hem; size 1: 15 pixels high. Knocked out it is upside down, its eye a cross */
static void jelly(struct scope_dl *dl, float x, float y, float size, bool left, bool out, float t)
{
	const float d = left ? -1.0f : 1.0f, up = out ? -1.0f : 1.0f;

	arc(dl, x, y, 7.0f * size, 8.0f * size, out ? LOW_HALF : TOP_HALF);
	stroke(dl, x - 7.0f * size, y, x + 7.0f * size, y);
	for (int k = -1; k <= 1; k++) {
		const float from_x = x + 4.5f * size * (float)k, swing = 2.2f * size * sinf(t + 1.3f * (float)k);

		stroke(dl, from_x, y, from_x + swing, y + 6.5f * size * up);
	}
	const float ex = x + 2.2f * size * d, ey = y - 3.6f * size * up;

	if (out) cross(dl, x, ey, 1.8f * size);
	else {
		arc(dl, ex, ey, 2.3f * size, 2.3f * size, 0xff);
		if (size > 0.9f) stroke(dl, ex + 0.9f * d, ey - 1.0f, ex + 0.9f * d, ey + 1.0f);
	}
}

/* What a Jelly leaves to collect: a cut stone that glints */
static void gem(struct scope_dl *dl, float x, float feet)
{
	const float g = (float)(frame % 50) * (6.0f / 50.0f) - 3.0f;

	stroke(dl, x - 3.5f, feet - 10.0f, x + 3.5f, feet - 10.0f);
	stroke(dl, x + 3.5f, feet - 10.0f, x + 6.0f, feet - 6.5f);
	stroke(dl, x + 6.0f, feet - 6.5f, x, feet - 0.5f);
	stroke(dl, x, feet - 0.5f, x - 6.0f, feet - 6.5f);
	stroke(dl, x - 6.0f, feet - 6.5f, x - 3.5f, feet - 10.0f);
	stroke(dl, x + g, feet - 10.0f, x, feet - 0.5f);
}

static void figures(struct scope_dl *dl, float bright)
{
	const float t = (float)(frame % 25) * (SCOPE_TAU / 25.0f);

	for (int i = 0; i < BB_FIGURES; i++) {
		const uint8_t what = mem[BB_PLAYER + i], pose = mem[BB_FRAME + i];
		const float x = (float)mem[BB_X + i] - 12.0f, feet = (float)mem[BB_Y + i] - 29.0f;

		if (!what || feet < 22.0f) continue;   /* (the monsters wait above the level, and fall in) */
		dl->bright = bright;
		if (i < 2) {
			/* the game's pictures: 0 to 3 to the right, 4 to 7 to the left, then two each while it blows */
			const bool blows = pose >= 8 && pose < 12, left = pose < 8 ? pose >= 4 : pose >= 10;

			if (what == BB_DYING) fizz_hit(dl, x, feet, t);
			else if (what != BB_BACK || frame & 4) fizz(dl, x, feet, left, blows, air[i]);   /* safe for a while: it blinks */
			if (mem[BB_BUSY] && what == BB_ALIVE) scope_circle(dl, px(x), py(feet - 9.0f), 15.0f * SCALE, 0xff);
		} else if (what == BB_ALIVE_MONSTER) {
			jelly(dl, x, feet - 7.0f, 1.0f, (pose & 7) >= 4, false, t + (float)i);
		} else if (what == BB_KNOCKED || what == BB_FALLING) {
			jelly(dl, x, feet - 8.0f, 1.0f, false, true, 2.0f * t);
		} else {
			gem(dl, x, feet);
		}
	}
}

static void bubbles(struct scope_dl *dl)
{
	for (int i = 0; i < BB_BUBBLES; i++) {
		const uint8_t what = mem[BB_BUBBLE + i];
		const float x = (float)mem[BB_BUBBLE_X + i] - 12.0f, y = (float)mem[BB_BUBBLE_Y + i] - 37.0f;
		const float t = (float)(frame % 50) * (SCOPE_TAU / 50.0f) + (float)i;

		if (what >= BB_GONE || mem[BB_BUSY]) continue;
		dl->bright = 2.0f;
		if (what < BB_FLOATS) {
			scope_circle(dl, px(x), py(y), (3.0f + (float)what) * SCALE, 0xff);
		} else if (what < BB_BURSTS) {
			const bool caught = what >= BB_CAUGHT;
			const float r = caught ? 10.0f : 8.0f, wobble = 0.5f * sinf(t);

			arc(dl, x, y, r + wobble, r - wobble, 0xff);
			if (caught) jelly(dl, x, y + 1.5f, 0.65f, sinf(t) < 0.0f, false, 2.0f * t);
			else arc(dl, x, y, 5.0f, 5.0f, 0x02);   /* the light in it */
		} else {   /* its skin flies apart */
			const float r = 7.0f + (float)(what - BB_BURSTS) * 0.6f;

			arc(dl, x, y, r, r, 0x55);
		}
	}
}

void bubble_game_draw(struct scope_dl *dl, bool demo, const char *press)
{
	char s[32];

	if (!(dl->round_r > 0.0f)) {   /* a scope: the round picture made to fit its +-1 */
		scope_dl_round(dl, SCOPE_TUBE_R);
		scope_dl_gain(dl, SCOPE_SIZE_FULL / SCOPE_TUBE_R, SCOPE_SIZE_FULL / SCOPE_TUBE_R);
	}
	if (card) {
		scope_text(dl, won ? "LEVEL 1 DONE" : "GAME OVER", 0.0f, 0.25f, 0.14f);
		snprintf(s, sizeof s, "SCORE %s", score);
		scope_text(dl, s, 0.0f, -0.02f, 0.1f);
		scope_text(dl, demo ? press : "ONCE MORE", 0.0f, -0.3f, 0.08f);
		return;
	}

	const float was = dl->bright;

	level(dl, 2.0f);
	figures(dl, 3.0f);
	bubbles(dl);
	dl->bright = was;
	if (demo) snprintf(s, sizeof s, "%s", press);
	else snprintf(s, sizeof s, "%s", score);
	scope_text(dl, s, 0.0f, 0.9f, 0.07f);
	if (!demo) {
		snprintf(s, sizeof s, "LIVES %d", mem[BB_LIVES] % 10);
		scope_text(dl, s, 0.0f, -0.9f, 0.06f);
	}
}
