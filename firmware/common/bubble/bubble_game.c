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
static bool left_of[BB_FIGURES];   /* which way each figure looks */
static uint8_t was_x[BB_FIGURES];
static char score[8];

static bool begin(void)
{
	uint8_t *ram = c64_reset();

	mem = ram;
	memcpy(ram, from + 1, 65536);
	memset(left_of, 0, sizeof left_of);
	memcpy(was_x, ram + BB_X, sizeof was_x);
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
	for (int i = 0; i < BB_FIGURES; i++) {
		const uint8_t x = mem[BB_X + i];

		if (x != was_x[i]) left_of[i] = x < was_x[i];
		was_x[i] = x;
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
			stroke(dl, a + 2.0f, top + 7.0f, b - 2.0f, top + 7.0f);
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

/* The player: a wedge on a base line, its point where he looks */
static void wedge(struct scope_dl *dl, float x, float feet, bool left)
{
	const float d = left ? -1.0f : 1.0f;

	stroke(dl, x - 7.0f * d, feet - 1.0f, x - 7.0f * d, feet - 15.0f);
	stroke(dl, x - 7.0f * d, feet - 15.0f, x + 8.0f * d, feet - 8.0f);
	stroke(dl, x + 8.0f * d, feet - 8.0f, x - 7.0f * d, feet - 1.0f);
}

/* A monster: a diamond; turned by turn (radians) it tumbles */
static void diamond(struct scope_dl *dl, float x, float y, float r, float turn)
{
	const float c = r * cosf(turn), s = r * sinf(turn);

	stroke(dl, x + c, y + s, x - s, y + c);
	stroke(dl, x - s, y + c, x - c, y - s);
	stroke(dl, x - c, y - s, x + s, y - c);
	stroke(dl, x + s, y - c, x + c, y + s);
}

static void figures(struct scope_dl *dl, float bright)
{
	for (int i = 0; i < BB_FIGURES; i++) {
		const uint8_t what = mem[BB_PLAYER + i];
		const float x = (float)mem[BB_X + i] - 12.0f, feet = (float)mem[BB_Y + i] - 29.0f;
		const float t = (float)(frame % 25) * (SCOPE_TAU / 25.0f);

		if (!what || feet < 22.0f) continue;   /* (the monsters wait above the level, and fall in) */
		dl->bright = bright;
		if (i < 2) {
			if (what == BB_DYING) diamond(dl, x, feet - 8.0f, 8.0f, t);
			else if (what != BB_BACK || frame & 4) wedge(dl, x, feet, left_of[i]);   /* safe for a while: it blinks */
			if (mem[BB_BUSY] && what == BB_ALIVE) scope_circle(dl, px(x), py(feet - 8.0f), 14.0f * SCALE, 0xff);
		} else if (what == BB_ALIVE_MONSTER) {
			diamond(dl, x, feet - 9.0f, 8.0f, 0.0f);
			const float eye = left_of[i] ? -3.0f : 3.0f;

			stroke(dl, x + eye, feet - 12.0f, x + eye, feet - 6.0f);
		} else if (what == BB_KNOCKED || what == BB_FALLING) {
			diamond(dl, x, feet - 9.0f, 7.0f, t);
		} else {   /* what it left to collect */
			stroke(dl, x - 5.0f, feet - 6.0f, x + 5.0f, feet - 6.0f);
			stroke(dl, x, feet - 11.0f, x, feet - 1.0f);
		}
	}
}

static void bubbles(struct scope_dl *dl)
{
	for (int i = 0; i < BB_BUBBLES; i++) {
		const uint8_t what = mem[BB_BUBBLE + i];
		const float x = (float)mem[BB_BUBBLE_X + i] - 12.0f, y = (float)mem[BB_BUBBLE_Y + i] - 37.0f;

		if (what >= BB_GONE || mem[BB_BUSY]) continue;
		dl->bright = 2.0f;
		if (what < BB_FLOATS) {
			scope_circle(dl, px(x), py(y), (3.0f + (float)what) * SCALE, 0xff);
		} else if (what < BB_CAUGHT) {
			scope_circle(dl, px(x), py(y), 8.0f * SCALE, 0xff);
		} else if (what < BB_BURSTS) {
			scope_circle(dl, px(x), py(y), 9.0f * SCALE, 0xff);
			diamond(dl, x, y, 5.0f, (float)(frame % 50) * (SCOPE_TAU / 50.0f));
		} else {   /* four sparks fly apart */
			const float r = 5.0f + (float)(what - BB_BURSTS) * 0.6f;

			for (int k = 0; k < 4; k++) {
				const float sx = k & 1 ? 1.0f : -1.0f, sy = k & 2 ? 1.0f : -1.0f;

				stroke(dl, x + sx * r * 0.7f, y + sy * r * 0.7f, x + sx * r, y + sy * r);
			}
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
