/* See frogger_game.h */
#include "frogger_game.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "frogger_mem.h"

#define CARD_FRAMES 200      /* GAME OVER */
#define OVER_FRAMES 50       /* no life and no frog for so long: it's over */
#define IDLE_FRAMES 3000     /* a minute without a button */
#define DEMO_FRAMES 6000

#define SCALE 0.0077f        /* picture units per C64 pixel: the outer bays just fit the round screen */
#define MID_X 160.0f
#define SCOPE_GAIN (0.97f / (160.0f * SCALE))    /* a scope: all 320 pixels in its 10 cm, less the drift */
#define MID_Y 104.0f

#define LANES 8              /* from the start to the bank: four of the road, four of the river */
#define ROAD 4
static const uint8_t lane_row[LANES] = {21, 19, 17, 15, 11, 9, 7, 5};

static struct lane {
	uint8_t is[40];          /* its characters */
	uint8_t odd;             /* frames it has looked otherwise without having moved */
	int8_t dir;              /* 1: to the right, -1; 0: not known yet */
	uint8_t since, period;   /* frames since it moved, and between two moves */
} lanes[LANES];

static const struct c64_state *from;
static const uint8_t *mem;
static uint32_t frame;
static float frog_x;         /* where the frog is drawn, gliding along with its lane */
static float friend_x;
static int hop;              /* frames its legs stay stretched */
static uint8_t was_x, was_y;
static float snake_x;
static int snake_dir;
static int still, shown;     /* frames without a button; frames since the start */
static int card, over;       /* frames it still shows; frames without a life */
static int lost, homes;
static uint8_t at_home;      /* the bays with a frog in them */
static long score;

/* The demo's player */
static int think, hold;
static uint8_t stick;

static float sprite_x(int i) { return (float)(c64_vic(2 * i) | (c64_vic(0x10) >> i & 1) << 8) - 12.0f; }   /* its middle */
static bool sprite_on(int i) { return c64_vic(0x15) >> i & 1; }
static uint8_t sprite_ptr(int i) { return mem[FR_POINTERS + i]; }

static bool begin(void)
{
	uint8_t *ram = c64_reset();

	mem = ram;
	memcpy(ram, from + 1, 65536);
	c64_game_roms((const uint8_t *)(from + 1) + 65536);
	memset(lanes, 0, sizeof lanes);
	for (int k = 0; k < LANES; k++) {
		lanes[k].period = 13;
		memcpy(lanes[k].is, mem + FR_SCREEN + 40 * lane_row[k], 40);
	}
	hop = over = hold = 0;
	at_home = 0;
	snake_dir = 1;
	think = 40;              /* by then every lane has moved */
	if (!c64_game_start(from)) return false;
	frog_x = sprite_x(FR_FROG);
	friend_x = snake_x = -100.0f;
	was_x = c64_vic(0);
	was_y = c64_vic(1);
	return true;
}

bool frogger_game_start(const struct c64_state *st)
{
	from = st;
	card = still = shown = lost = homes = 0;
	score = 0;
	c64_on_line(NULL);
	return begin();
}

bool frogger_game_idle(void) { return still >= IDLE_FRAMES; }
bool frogger_game_demo_over(void) { return shown >= DEMO_FRAMES && !card; }
int frogger_game_lost(void) { return lost; }
int frogger_game_homes(void) { return homes; }
const uint8_t *frogger_game_ram(void) { return mem; }

/* The game copies a lane's rows on by one character while the frame runs, so one may be caught halfway: something else
   than a step counts only when it stays */
static void watch(struct lane *l, const uint8_t *now)
{
	int dir = 0;

	if (l->since < 255) l->since++;
	if (!memcmp(now, l->is, 40)) { l->odd = 0; return; }
	if (!memcmp(now + 1, l->is, 39)) dir = 1;
	else if (!memcmp(now, l->is + 1, 39)) dir = -1;
	else if (++l->odd < 3) return;
	if (dir) {
		if (dir == l->dir && l->since >= 3 && l->since < 60) l->period = l->since;
		l->dir = (int8_t)dir;
		l->since = 0;
	}
	l->odd = 0;
	memcpy(l->is, now, 40);
}

/* The game moves a lane by 8 pixels at a time; here it glides, around where the game has it: at most 4 off */
static float glide(const struct lane *l)
{
	const float t = (float)l->since / (float)l->period;

	return (float)l->dir * (8.0f * (t < 1.0f ? t : 1.0f) - 4.0f);
}

/* The river's lane under a sprite at this height, or NULL */
static const struct lane *afloat(int y)
{
	const int row = (FR_START_Y - y + 8) / 16;   /* 0 the start, 5 the median */

	return row >= 6 && row <= 9 ? &lanes[row - 2] : NULL;
}

/* The program has stopped: BASIC waits for a line (the KERNAL's loop for a key at $E5CD) */
static bool in_basic(void) { return c64_pc() >= 0xe5cd && c64_pc() <= 0xe5d6; }

static float follow(float x, float to)
{
	const float d = to - x;

	return d > 24.0f || d < -24.0f ? to : x + (d > 3.0f ? 3.0f : d < -3.0f ? -3.0f : d);
}

static bool run(uint8_t joystick)
{
	frame++;
	shown++;
	if (card) {
		if (--card) return true;   /* the C64 waits, silent */
		return begin();
	}
	/* The game's own bug: a hop to the right on a log while the log's step, too, takes the frog over x = 255 stops it
	   with BASIC's ILLEGAL QUANTITY ERROR. So there it only rides on, for the two steps that takes */
	const struct lane *under = afloat(c64_vic(1));

	if (under && under->dir > 0 && !(c64_vic(0x10) & 1) && c64_vic(0) >= 228) joystick &= (uint8_t)~C64_RIGHT;
	if (!c64_game_frame(joystick)) return false;

	const bool play = frogger_in_play(mem) && !in_basic();

	if (play) {
		for (int k = 0; k < LANES; k++) watch(&lanes[k], mem + FR_SCREEN + 40 * lane_row[k]);
		score = 0;
		for (int i = 0; i < 7; i++) score = 10 * score + mem[FR_SCORE + i] % 16 % 10;
		uint8_t now = 0;
		for (int i = 0; i < FR_BAYS; i++) if (sprite_on(FR_BAY + i) && sprite_ptr(FR_BAY + i) == FR_HOME) now |= (uint8_t)(1 << i);
		for (int i = 0; i < FR_BAYS; i++) homes += now >> i & ~at_home >> i & 1;
		at_home = now;
	}
	/* The frog: on a log its steps are the log's */
	const uint8_t x = c64_vic(0), y = c64_vic(1);
	under = afloat(y);

	if (hop) hop--;
	if (y != was_y || (x != was_x && !under)) hop = 4;
	was_x = x;
	was_y = y;
	frog_x = follow(frog_x, sprite_x(FR_FROG) + (under ? glide(under) : 0.0f));
	under = afloat(c64_vic(2 * FR_FRIEND + 1));
	friend_x = follow(friend_x, sprite_x(FR_FRIEND) + (under ? glide(under) : 0.0f));
	if (sprite_x(FR_SNAKE) != snake_x) snake_dir = sprite_x(FR_SNAKE) > snake_x ? 1 : -1;
	snake_x = sprite_x(FR_SNAKE);

	/* After the last life: our own card, then from the start (not the game's hall of fame, which wants a name typed) */
	over = !play || (mem[FR_LIVES] == '0' && !sprite_on(FR_FROG)) ? over + 1 : 0;
	if (over >= OVER_FRAMES) {
		lost++;
		card = CARD_FRAMES;
		for (uint8_t r = 0; r < 3; r++) sid_out((uint8_t)(4 + 7 * r), 0, 0);   /* no note hangs */
		sid_out(0x18, 0, 0);
	}
	return true;
}

bool frogger_game_play(bool left, bool right, bool up, bool down)
{
	still = left || right || up || down ? 0 : still + 1;
	return run((uint8_t)(left * C64_LEFT | right * C64_RIGHT | up * C64_UP | down * C64_DOWN));
}

/* ---------------------------------------------------------------- the demo's player */

#define STEP 14              /* frames for a hop: the game answers after about 6, the way takes 5 */
#define DEEP 6               /* so many hops ahead */
#define ROWS 11              /* 0 the start, 1 to 4 the road, 5 the median, 6 to 9 the river, 10 the bays */
#define COLUMNS 40           /* its middle, in 8 pixels: it only ever moves by those */

static bool bay_open(int i) { return !sprite_on(FR_BAY + i) || sprite_ptr(FR_BAY + i) == FR_FLY; }

/* At this place from frame t0 to t1 from now: where it is then, or -1 if it doesn't live */
static int stay(int row, int col, int t0, int t1)
{
	if (col < 2 || col >= COLUMNS - 1) return -1;
	if (row == 0) return col;
	if (row == 5) {
		const float d = snake_x - 8.0f * (float)col;

		return sprite_on(FR_SNAKE) && c64_vic(2 * FR_SNAKE + 1) == 154 && t0 < 60 && d < 40.0f && d > -40.0f ? -1 : col;
	}
	if (row == 10) return col % 8 == 4 && bay_open(col / 8) ? col : -1;

	const struct lane *l = &lanes[row < 5 ? row - 1 : row - 2];
	const int s0 = (l->since + t0) / l->period, s1 = (l->since + t1) / l->period;

	if (row < 5) {           /* nothing may come over it */
		for (int s = s0; s <= s1; s++) {
			for (int c = col - 2; c <= col + 1; c++) if (l->is[(c - l->dir * s + 80) % 40] != FR_BLANK) return -1;
		}
		return col;
	}
	for (int c = col - 1; c <= col; c++) {   /* it must stand on something, and not on the crocodile */
		const uint8_t ch = l->is[(c - l->dir * s0 + 80) % 40];

		if (ch == FR_BLANK || (ch >= FR_CROC && ch < 0xc0)) return -1;
	}
	col += l->dir * (s1 - s0);
	return col >= 2 && col < COLUMNS - 1 ? col : -1;
}

/* How good a place is: the way up, on the river also near an open bay */
static int worth(int row, int col)
{
	int near = 99;

	if (row == 10) return 200;
	for (int i = 0; i < FR_BAYS; i++) {
		const int d = col - (8 * i + 4);

		if (bay_open(i) && (d < 0 ? -d : d) < near) near = d < 0 ? -d : d;
	}
	return 12 * row - near;
}

/* All places it can get to in the next hops, and the first hop on the way to the best of them */
static uint8_t plan(void)
{
	static const int8_t up[5] = {1, 0, 0, 0, -1}, side[5] = {0, 0, -1, 1, 0};
	static const uint8_t dir[5] = {C64_UP, 0, C64_LEFT, C64_RIGHT, C64_DOWN};
	static uint8_t reach[2][ROWS][COLUMNS];   /* 0: not; else the first hop, from 1 (static: the Pico's stack is small) */
	const int row0 = (FR_START_Y - c64_vic(1) + 8) / 16, col0 = (int)(sprite_x(FR_FROG) + 4.0f) / 8;
	int best = -1000, take = 1;

	if (row0 < 0 || row0 >= ROWS - 1 || col0 < 0 || col0 >= COLUMNS) return 0;
	memset(reach, 0, sizeof reach);
	reach[0][row0][col0] = 1;
	for (int n = 0; n < DEEP; n++) {
		uint8_t (*const now)[COLUMNS] = reach[n & 1], (*const then)[COLUMNS] = reach[~n & 1];

		memset(then, 0, sizeof reach[0]);
		for (int row = 0; row < ROWS; row++) for (int col = 0; col < COLUMNS; col++) {
			if (!now[row][col]) continue;
			if (row == 10) {     /* home, the sooner the better */
				if (300 - n > best) { best = 300 - n; take = now[row][col] - 1; }
				continue;
			}
			const int c = stay(row, col, n * STEP, n * STEP + STEP / 2);

			if (c < 0) continue;
			for (int a = 0; a < 5; a++) {
				const int r2 = row + up[a];
				int c2;

				if (r2 < 0 || (c2 = stay(r2, c + side[a], n * STEP + STEP / 2, (n + 1) * STEP)) < 0) continue;
				if (!then[r2][c2]) then[r2][c2] = n ? now[row][col] : (uint8_t)(a + 1);
			}
		}
	}
	for (int row = 0; row < ROWS; row++) for (int col = 0; col < COLUMNS; col++) {
		const int first = reach[DEEP & 1][row][col];

		if (first && worth(row, col) > best) { best = worth(row, col); take = first - 1; }
	}
	return dir[take];
}

bool frogger_game_demo(uint32_t random)
{
	if (card) return run(0);
	if (--think <= 0) {
		think = STEP + (random % 8 == 0 ? (int)(random >> 8) % 9 : 0);
		stick = sprite_on(FR_FROG) && sprite_ptr(FR_FROG) != FR_SKULL ? plan() : 0;
		hold = 4;
	}
	return run(hold > 0 && hold-- ? stick : 0);
}

/* ---------------------------------------------------------------- the picture */

static float px(float x) { return (x - MID_X) * SCALE; }
static float py(float y) { return (MID_Y - y) * SCALE; }
static float reach;          /* no centre can be further out (+-2.5 V): on the DG7-32 that is before the screen's edge */
static void stroke(struct scope_dl *dl, float x1, float y1, float x2, float y2)
{
	if (fabsf(px(0.5f * (x1 + x2))) <= reach) scope_line(dl, px(x1), py(y1), px(x2), py(y2));
}
static void arc(struct scope_dl *dl, float x, float y, float rx, float ry, uint8_t mask)
{
	if (fabsf(px(x)) <= reach) scope_ellipse(dl, px(x), py(y), rx * SCALE, ry * SCALE, mask);
}

/* octants */
enum { ALL = 0xff, TOP = 0x0f, BOTTOM = 0xf0, LEFT_HALF = 0xc3, RIGHT_HALF = 0x3c };

#define DIM 1.0f
#define LIT 2.0f
#define FROG 3.0f

/* A box with the middle at x, y */
static void box(struct scope_dl *dl, float x, float y, float w, float h)
{
	stroke(dl, x - w, y - h, x + w, y - h);
	stroke(dl, x - w, y + h, x + w, y + h);
	stroke(dl, x - w, y - h, x - w, y + h);
	stroke(dl, x + w, y - h, x + w, y + h);
}

/* a, b: its ends. Bark below, the cut end to the right, with a ring */
static void a_log(struct scope_dl *dl, float a, float b, float y)
{
	dl->bright = LIT;
	stroke(dl, a + 3.0f, y - 6.0f, b - 3.0f, y - 6.0f);
	stroke(dl, a + 3.0f, y + 6.0f, b - 3.0f, y + 6.0f);
	arc(dl, a + 3.0f, y, 3.0f, 6.0f, LEFT_HALF);
	arc(dl, b - 3.0f, y, 3.0f, 6.0f, ALL);
	dl->bright = DIM;
	arc(dl, b - 3.0f, y, 1.2f, 2.6f, ALL);
	for (float x = a + 9.0f; x + 12.0f < b - 6.0f; x += 24.0f) {
		stroke(dl, x, y - 2.0f, x + 10.0f, y - 2.0f);
		if (x + 20.0f < b - 6.0f) stroke(dl, x + 10.0f, y + 2.5f, x + 20.0f, y + 2.5f);
	}
}

static void a_turtle(struct scope_dl *dl, float x, float y, float d)
{
	const float paddle = 1.2f * sinf((float)(frame % 40) * (SCOPE_TAU / 40.0f));

	dl->bright = LIT;
	arc(dl, x, y, 5.0f, 4.6f, ALL);
	arc(dl, x + 6.6f * d, y, 1.7f, 1.5f, ALL);
	dl->bright = DIM;
	arc(dl, x, y, 2.4f, 2.2f, ALL);
	for (int s = -1; s <= 1; s += 2) {
		stroke(dl, x + 3.2f * d, y + 3.6f * (float)s, x + (5.0f + paddle) * d, y + 6.6f * (float)s);
		stroke(dl, x - 3.2f * d, y + 3.6f * (float)s, x - (5.0f + paddle) * d, y + 6.4f * (float)s);
	}
}

static void a_truck(struct scope_dl *dl, float x, float y, float d)
{
	dl->bright = LIT;
	box(dl, x - 3.5f * d, y, 7.5f, 5.2f);
	stroke(dl, x + 5.5f * d, y - 4.4f, x + 9.0f * d, y - 4.4f);
	stroke(dl, x + 5.5f * d, y + 4.4f, x + 9.0f * d, y + 4.4f);
	stroke(dl, x + 5.5f * d, y - 4.4f, x + 5.5f * d, y + 4.4f);
	arc(dl, x + 9.0f * d, y, 2.5f, 4.4f, d > 0.0f ? RIGHT_HALF : LEFT_HALF);
	dl->bright = DIM;
	stroke(dl, x - 9.0f * d, y, x + 2.0f * d, y);
	stroke(dl, x + 8.0f * d, y - 3.0f, x + 8.0f * d, y + 3.0f);
}

/* An open racing car from above: a nose, four wheels, the wing at the back */
static void a_racer(struct scope_dl *dl, float x, float y, float d)
{
	dl->bright = LIT;
	stroke(dl, x - 5.0f * d, y - 2.8f, x + 7.5f * d, y - 0.8f);
	stroke(dl, x - 5.0f * d, y + 2.8f, x + 7.5f * d, y + 0.8f);
	stroke(dl, x - 7.0f * d, y - 5.0f, x - 7.0f * d, y + 5.0f);
	for (int s = -1; s <= 1; s += 2) {
		stroke(dl, x - 5.0f * d, y + 5.4f * (float)s, x - 1.5f * d, y + 5.4f * (float)s);
		stroke(dl, x + 3.0f * d, y + 4.6f * (float)s, x + 6.0f * d, y + 4.6f * (float)s);
	}
	dl->bright = DIM;
	arc(dl, x - 1.5f * d, y, 1.6f, 1.4f, ALL);
}

static void a_car(struct scope_dl *dl, float x, float y, float d)
{
	dl->bright = LIT;
	stroke(dl, x - 5.0f, y - 4.6f, x + 5.0f, y - 4.6f);
	stroke(dl, x - 5.0f, y + 4.6f, x + 5.0f, y + 4.6f);
	arc(dl, x - 5.0f, y, 2.5f, 4.6f, LEFT_HALF);
	arc(dl, x + 5.0f, y, 2.5f, 4.6f, RIGHT_HALF);
	dl->bright = DIM;
	stroke(dl, x + 3.0f * d, y - 3.6f, x + 3.0f * d, y + 3.6f);
	stroke(dl, x - 3.6f * d, y - 3.6f, x - 3.6f * d, y + 3.6f);
}

/* A bulldozer: tracks, a round cabin, its blade in front */
static void a_digger(struct scope_dl *dl, float x, float y, float d)
{
	dl->bright = LIT;
	stroke(dl, x - 6.5f * d, y - 5.2f, x + 3.5f * d, y - 5.2f);
	stroke(dl, x - 6.5f * d, y + 5.2f, x + 3.5f * d, y + 5.2f);
	arc(dl, x - 1.5f * d, y, 4.2f, 3.4f, ALL);
	stroke(dl, x + 6.8f * d, y - 6.0f, x + 6.8f * d, y + 6.0f);
	dl->bright = DIM;
	stroke(dl, x + 2.8f * d, y - 1.5f, x + 6.8f * d, y - 1.5f);
	stroke(dl, x + 2.8f * d, y + 1.5f, x + 6.8f * d, y + 1.5f);
}

/* 64 pixels long, its head to the right; it snaps */
static void a_croc(struct scope_dl *dl, float x, float y)
{
	const float snap = frame % 50 < 25 ? 3.0f : 0.6f;

	dl->bright = LIT;
	arc(dl, x + 32.0f, y, 13.0f, 5.0f, ALL);
	stroke(dl, x, y + 1.0f, x + 20.0f, y - 2.5f);   /* the tail */
	stroke(dl, x, y + 1.0f, x + 20.0f, y + 2.5f);
	stroke(dl, x + 44.0f, y - 2.2f, x + 63.0f, y - snap);   /* the jaws */
	stroke(dl, x + 44.0f, y + 2.2f, x + 63.0f, y + snap);
	arc(dl, x + 46.0f, y - 3.6f, 1.8f, 1.6f, ALL);
	arc(dl, x + 46.0f, y + 3.6f, 1.8f, 1.6f, ALL);
	dl->bright = DIM;
	for (int i = 0; i < 3; i++) {   /* its back; its teeth */
		const float bx = x + 24.0f + 6.0f * (float)i, tx = x + 51.0f + 4.0f * (float)i;

		stroke(dl, bx, y - 2.0f, bx + 3.0f, y);
		stroke(dl, bx + 3.0f, y, bx, y + 2.0f);
		if (snap > 1.0f) stroke(dl, tx, y - 2.4f, tx + 1.0f, y - 0.4f);
	}
	for (int s = -1; s <= 1; s += 2) {
		stroke(dl, x + 23.0f, y + 3.6f * (float)s, x + 20.0f, y + 7.0f * (float)s);
		stroke(dl, x + 39.0f, y + 4.2f * (float)s, x + 42.0f, y + 7.0f * (float)s);
	}
}

/* A thing two or more characters wide that begins here; at the left edge its first ones may be gone already */
static bool begins(const uint8_t *is, int c, uint8_t first, uint8_t second)
{
	return c >= 0 ? is[c] == first : is[0] == second;
}

static void lane(struct scope_dl *dl, const struct lane *l, float y)
{
	const float off = glide(l), d = l->dir < 0 ? -1.0f : 1.0f;
	uint8_t is[40];

	for (int c = 0; c < 40; c++) is[c] = l->is[c] >= 0xc0 ? l->is[c] & 0x7f : l->is[c];   /* (BASIC's cursor blinks in it now and then) */
	for (int c = -1; c < 40; c++) {
		const float x = 8.0f * (float)c + off;

		if (begins(is, c, FR_TURTLE, FR_TURTLE_2)) a_turtle(dl, x + 8.0f, y, d);
		else if (begins(is, c, FR_RACER, FR_RACER_2)) a_racer(dl, x + 8.0f, y, d);
		else if (begins(is, c, FR_CAR, FR_CAR_2)) a_car(dl, x + 8.0f, y, d);
		else if (begins(is, c, FR_DIGGER, FR_DIGGER_2)) a_digger(dl, x + 8.0f, y, d);
		else if (c >= 0 ? is[c] == FR_TRUCK : is[0] == FR_TRUCK_2) a_truck(dl, x + (c < 0 && is[1] != FR_TRUCK_2 ? 4.0f : 12.0f), y, d);
		if (c < 0) continue;
		if (is[c] >= FR_CROC && is[c] <= FR_CROC_END && (c == 0 || is[c - 1] < FR_CROC)) a_croc(dl, x - 4.0f * (float)(is[c] - FR_CROC), y);
		if (is[c] == FR_LOG_LEFT || (c == 0 && (is[0] == FR_LOG || is[0] == FR_LOG_RIGHT))) {
			int end = c;

			while (end < 40 && (is[end] == FR_LOG_LEFT || is[end] == FR_LOG)) end++;
			/* one that goes on beyond the edge: the screen's edge cuts it there */
			a_log(dl, is[c] == FR_LOG_LEFT ? x : x - 24.0f, end < 40 ? 8.0f * (float)end + 8.0f + off : 344.0f, y);
		}
	}
}

/* The bank with its bays, and the two strips to rest on */
static void land(struct scope_dl *dl)
{
	dl->bright = LIT;
	stroke(dl, 0.0f, 9.0f, 320.0f, 9.0f);
	for (int i = 0; i <= FR_BAYS; i++) {   /* the bank between two bays: to its right the next */
		const float a = i ? 64.0f * (float)i - 16.0f : 0.0f, b = i < FR_BAYS ? 64.0f * (float)i + 16.0f : 320.0f;

		stroke(dl, a, 40.0f, b, 40.0f);
		if (i) stroke(dl, a, 16.0f, a, 40.0f);
		if (i < FR_BAYS) {
			stroke(dl, b, 16.0f, b, 40.0f);
			stroke(dl, b, 16.0f, b + 32.0f, 16.0f);
		}
	}
	stroke(dl, 0.0f, 104.0f, 320.0f, 104.0f);
	stroke(dl, 0.0f, 120.0f, 320.0f, 120.0f);
	stroke(dl, 0.0f, 184.0f, 320.0f, 184.0f);
	stroke(dl, 0.0f, 200.0f, 320.0f, 200.0f);
	dl->bright = DIM;
	for (int i = 1; i < FR_BAYS; i++) {    /* grass */
		const float x = 64.0f * (float)i;

		for (int k = -1; k <= 1; k++) stroke(dl, x + 7.0f * (float)k, 32.0f, x + 7.0f * (float)k + (float)k * 2.0f, 25.0f);
	}
}

/* The frog from above, turned: a point of it ahead and to its right becomes one of the picture */
struct turned { float x, y, ax, ay, size; };
static void leg(struct scope_dl *dl, const struct turned *t, float a1, float s1, float a2, float s2)
{
	const float k = t->size;

	stroke(dl, t->x + k * (a1 * t->ax - s1 * t->ay), t->y + k * (a1 * t->ay + s1 * t->ax),
	       t->x + k * (a2 * t->ax - s2 * t->ay), t->y + k * (a2 * t->ay + s2 * t->ax));
}
static void spot(struct scope_dl *dl, const struct turned *t, float a, float s, float ra, float rs)
{
	const float k = t->size;
	const bool upright = t->ax == 0.0f;

	arc(dl, t->x + k * (a * t->ax - s * t->ay), t->y + k * (a * t->ay + s * t->ax), k * (upright ? rs : ra), k * (upright ? ra : rs), ALL);
}

static void a_frog(struct scope_dl *dl, float x, float y, uint8_t ptr, bool jumps, float size)
{
	const struct turned t = {x, y, ptr == FR_RIGHT ? 1.0f : ptr == FR_LEFT ? -1.0f : 0.0f,
	                         ptr == FR_DOWN ? 1.0f : ptr == FR_RIGHT || ptr == FR_LEFT ? 0.0f : -1.0f, size};

	spot(dl, &t, -0.5f, 0.0f, 5.2f, 3.8f);
	for (int i = -1; i <= 1; i += 2) {
		const float s = (float)i;

		spot(dl, &t, 4.6f, 2.5f * s, 1.5f, 1.5f);   /* its eyes stand out */
		if (jumps) {
			leg(dl, &t, 2.5f, 3.0f * s, 7.5f, 6.0f * s);
			leg(dl, &t, -3.5f, 3.0f * s, -7.0f, 4.5f * s);
			leg(dl, &t, -7.0f, 4.5f * s, -10.5f, 3.5f * s);
		} else {
			leg(dl, &t, 2.5f, 3.2f * s, 3.0f, 6.8f * s);
			leg(dl, &t, 3.0f, 6.8f * s, 6.0f, 7.2f * s);
			leg(dl, &t, -3.0f, 3.2f * s, 0.0f, 7.6f * s);
			leg(dl, &t, 0.0f, 7.6f * s, -5.5f, 7.6f * s);
		}
	}
}

/* Run over, or drowned: flat, crosses for eyes */
static void a_flat_frog(struct scope_dl *dl, float x, float y)
{
	arc(dl, x, y - 1.0f, 6.0f, 5.0f, ALL);
	for (int i = -1; i <= 1; i += 2) {
		const float s = (float)i, e = x + 2.5f * s;

		stroke(dl, e - 1.3f, y - 3.3f, e + 1.3f, y - 0.7f);
		stroke(dl, e - 1.3f, y - 0.7f, e + 1.3f, y - 3.3f);
		stroke(dl, x + 5.0f * s, y - 4.0f, x + 9.0f * s, y - 7.0f);
		stroke(dl, x + 5.0f * s, y + 2.0f, x + 9.0f * s, y + 6.0f);
	}
	arc(dl, x, y + 2.6f, 2.2f, 1.2f, TOP);
}

static void a_snake(struct scope_dl *dl, float x, float y, float d, bool other)
{
	for (int i = 0; i < 4; i++) arc(dl, x + (6.0f * (float)i - 10.0f) * d, y, 3.0f, 2.6f, ((i & 1) != 0) == other ? TOP : BOTTOM);
	arc(dl, x + 12.6f * d, y, 2.0f, 1.5f, ALL);
	stroke(dl, x + 14.6f * d, y, x + 17.0f * d, y);
}

static void a_fly(struct scope_dl *dl, float x, float y)
{
	const float flap = frame % 8 < 4 ? 2.0f : 3.4f;

	arc(dl, x, y, 1.8f, 4.2f, ALL);
	arc(dl, x - 4.8f, y - 1.5f, 3.4f, flap, ALL);
	arc(dl, x + 4.8f, y - 1.5f, 3.4f, flap, ALL);
	arc(dl, x, y - 5.4f, 1.4f, 1.2f, ALL);
}

/* A crocodile looks into the bay from the right; out: 1 only the tip of its jaws, 3 all of them */
static void jaws(struct scope_dl *dl, float right, float y, int out)
{
	const float tip = right - 8.0f * (float)out;

	stroke(dl, right, y - 5.5f, tip, y - 3.5f);
	stroke(dl, right, y + 5.5f, tip, y + 3.5f);
	stroke(dl, tip, y - 3.5f, right, y - 0.6f);
	stroke(dl, tip, y + 3.5f, right, y + 0.6f);
	for (int i = 0; i < out; i++) {
		const float x = tip + 2.5f + 6.0f * (float)i, in = 2.6f - 0.8f * (float)i;

		stroke(dl, x, y - in, x + 1.2f, y - in + 2.0f);
	}
	if (out > 2) arc(dl, right - 4.5f, y - 7.0f, 2.2f, 1.8f, ALL);
}

static void creatures(struct scope_dl *dl)
{
	dl->bright = LIT;
	for (int i = 0; i < FR_BAYS; i++) {
		const float x = 32.0f + 64.0f * (float)i, y = 29.0f;
		const uint8_t ptr = sprite_ptr(FR_BAY + i);

		if (!sprite_on(FR_BAY + i)) continue;
		if (ptr == FR_HOME) a_frog(dl, x, y, FR_DOWN, false, 1.0f);
		else if (ptr == FR_FLY) a_fly(dl, x, y);
		else if (ptr == FR_200) scope_text(dl, "200", px(x), py(y), 0.075f);
		else if (ptr >= FR_JAWS && ptr <= FR_JAWS_END) jaws(dl, x + 16.0f, y, FR_JAWS_END + 1 - ptr);
	}
	if (sprite_on(FR_SNAKE) && c64_vic(2 * FR_SNAKE + 1) == FR_START_Y - 80 && (sprite_ptr(FR_SNAKE) & 0xfe) != 0x32)
		a_snake(dl, snake_x, 112.0f, (float)snake_dir, sprite_ptr(FR_SNAKE) == FR_SNAKE_A);
	if (sprite_on(FR_FRIEND) && afloat(c64_vic(2 * FR_FRIEND + 1)))
		a_frog(dl, friend_x, (float)c64_vic(2 * FR_FRIEND + 1) - 42.0f, sprite_ptr(FR_FRIEND), false, 0.8f);
	if (!sprite_on(FR_FROG)) return;
	dl->bright = FROG;
	if (sprite_ptr(FR_FROG) == FR_SKULL) a_flat_frog(dl, frog_x, (float)c64_vic(1) - 42.0f);
	else a_frog(dl, frog_x, (float)c64_vic(1) - 42.0f, sprite_ptr(FR_FROG), hop > 0, 1.0f);
}

void frogger_game_draw(struct scope_dl *dl, bool demo, const char *press)
{
	char s[40];

	if (!(dl->round_r > 0.0f)) scope_dl_gain(dl, SCOPE_GAIN, SCOPE_GAIN);   /* a scope: the whole playfield, its corners too */
	reach = dl->gain_x > 0.0f ? 1.0f / dl->gain_x : 1.0f;
	if (card) {
		scope_text(dl, "GAME OVER", 0.0f, 0.25f, 0.14f);
		snprintf(s, sizeof s, "SCORE %ld", score);
		scope_text(dl, s, 0.0f, -0.02f, 0.1f);
		scope_text(dl, demo ? press : "ONCE MORE", 0.0f, -0.3f, 0.08f);
		return;
	}

	const float was = dl->bright;

	land(dl);
	for (int k = 0; k < LANES; k++) lane(dl, &lanes[k], 8.0f * (float)lane_row[k] + 8.0f);
	creatures(dl);
	dl->bright = was;
	if (demo) snprintf(s, sizeof s, "%s", press);
	else snprintf(s, sizeof s, "%ld", score);
	scope_text(dl, s, 0.0f, 0.93f, 0.08f);
	if (!demo && frogger_in_play(mem)) {
		snprintf(s, sizeof s, "LIVES %c  TIME %c%c", mem[FR_LIVES], mem[FR_TIME], mem[FR_TIME + 1]);
		scope_text(dl, s, 0.0f, -0.93f, 0.065f);
	}
}
