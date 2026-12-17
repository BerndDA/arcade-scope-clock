/* See giana_game.h */
#include "giana_game.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "scopegame.h"

#define READY_FRAMES 150     /* a stage takes 1.5 to 2 s to appear; longer: it waits for something */
#define TITLE_FRAMES 690     /* the title has rolled by once */
#define DEMO_FRAMES 3000     /* of the stages, in the demo */
#define IDLE_FRAMES 3000     /* a minute without a button */
#define SONG_FRAMES 3648     /* the title's song, 72.8 s, then it starts over; it begins as the title appears */

static uint8_t *mem;         /* the C64's RAM */
static scopegame_state_t st; /* 16 KB: what the picture is made from, taken as the beam passes */
static scopegame_shape_t shapes[SCOPEGAME_MAX];
static int nshapes = -1;     /* -1: nothing it can draw: not in a stage, nor the title */
static int away;             /* frames since the last stage or title */
static int titled, played;   /* frames of the title and of stages since the start */
static int still;            /* frames without a button; at the title: since it appeared */
static bool go;              /* fire was pressed at the title: again until the stage comes */
static uint32_t frame;
static char score[8];

/* A raster line starts: what VICE's scopevideo_line() takes there. The game moves things while the beam is
 * on its way, so each row of characters and each sprite is read where the VIC-II reads it */
static void line(int l)
{
	if (l < 20 || l > 251) return;
	const uint8_t d011 = c64_vic(0x11);
	const uint32_t screen = (uint32_t)(c64_vic(0x18) & 0xf0) << 6, row = (uint32_t)(l - 0x30) >> 3;

	if (l == 20) {
		memset(st.vic, 0, sizeof st.vic);
		st.bank = c64_vic_bank();
		memcpy(st.mem, mem + 0xc000, sizeof st.mem);
	}
	if (l == 0x33 + 8 * SCOPEGAME_SKY) st.sky = c64_vic(0x16);
	if (l == 0x33 + 8 * SCOPEGAME_ROW) {
		st.vic[0x11] = d011;
		st.vic[0x16] = c64_vic(0x16);
		st.vic[0x18] = c64_vic(0x18);
	}
	if (l >= 0x30 && row < 25 && (l & 7) == (d011 & 7))
		memcpy(st.mem + screen + row * 40, mem + 0xc000 + screen + row * 40, 40);
	for (int i = 0, en = c64_vic(0x15) & ~st.vic[0x15]; en >> i; i++) {
		const uint8_t bit = (uint8_t)(1 << i);

		if (!(en & bit) || c64_vic(2 * i + 1) != l) continue;
		st.vic[0x15] |= bit;
		st.vic[0x10] |= c64_vic(0x10) & bit;
		st.vic[0x1c] |= c64_vic(0x1c) & bit;
		st.vic[2 * i] = c64_vic(2 * i);
		st.vic[2 * i + 1] = (uint8_t)l;
		st.vic[0x27 + i] = c64_vic(0x27 + i);
		st.mem[screen + 0x3f8 + (uint32_t)i] = mem[0xc000 + screen + 0x3f8 + (uint32_t)i];
	}
	if (l == 251) nshapes = scopegame_shapes(&st, shapes, SCOPEGAME_MAX);
}

bool giana_game_start(const struct c64_state *state, bool straight_on)
{
	mem = c64_reset();
	memcpy(mem, state + 1, 65536);
	c64_on_line(line);
	nshapes = -1;
	away = titled = played = still = 0;
	go = straight_on;
	snprintf(score, sizeof score, "000000");
	return c64_game_start(state);
}

bool giana_game_stage(void) { return mem[0xc800 + 61] == '0'; }
bool giana_game_title(void) { return nshapes >= 0 && !giana_game_stage(); }
bool giana_game_demo_over(void) { return away > READY_FRAMES || played > DEMO_FRAMES; }
bool giana_game_idle(void) { return still >= (giana_game_title() ? 2 * SONG_FRAMES - 2 : IDLE_FRAMES); }
int giana_game_shapes(void) { return nshapes; }

bool giana_game_frame(uint8_t joystick)
{
	const bool runs = c64_game_frame(joystick);
	const int gone = away;

	frame++;
	away = nshapes < 0 ? away + 1 : 0;
	if (giana_game_title()) titled++;
	still = giana_game_title() && gone > 10 ? 0 : still + 1;
	if (nshapes >= 0 && giana_game_stage()) played++;
	if (nshapes >= 0 && giana_game_stage()) for (int i = 0; i < 6; i++) {
		const uint8_t c = mem[0xc800 + 42 + i];

		if (c >= '0' && c <= '9') score[i] = (char)c;
	}
	return runs;
}

bool giana_game_play(bool left, bool right, bool down, bool jump, bool fire)
{
	uint8_t j = (uint8_t)(left * C64_LEFT | right * C64_RIGHT | down * C64_DOWN);

	if (!giana_game_title() && (left || right || down || jump || fire)) still = 0;
	if (giana_game_stage()) {
		go = false;
		j |= (uint8_t)(jump * C64_UP | fire * C64_FIRE);
	} else {
		go |= (jump || fire) && giana_game_title();
		if (go ? frame / 12 & 1 : jump || fire) j = C64_FIRE;
		/* A high score asks for a name at the keyboard: it gets one */
		if (nshapes < 0 && frame % 10 == 0) c64_key((uint8_t)"CLOCK\r"[frame / 10 % 6]);
	}
	return giana_game_frame(j);
}

static int at_char(int x, int y) { return x >= 0 && x < 40 && y >= 0 && y < 25 ? mem[0xc800 + 40 * y + x] : 0; }

/* The demo's player: to the right, a jump where something is in the way, and whims */
static uint8_t player(uint32_t random)
{
	static int hold, whim, len;
	const int x = (c64_vic(0) - 24) / 8, y = (c64_vic(1) - 50) / 8;
	bool jump = false;

	for (int d = 2; d < 5; d++) {
		const int c = at_char(x + d, y + 2);

		jump |= (d < 4 && at_char(x + d, 22) == 0) || (d > 2 && c > 0 && c < 0xaa);
	}
	for (int i = 3; i < 8; i++) {
		const int dx = c64_vic(2 * i) - c64_vic(0), dy = c64_vic(2 * i + 1) - c64_vic(1);

		jump |= (c64_vic(0x15) >> i & 1) && mem[0xcbf8 + i] != 0xc0 && dx >= 8 && dx < 44 && dy > -24 && dy < 24;
	}
	hold = hold > 0 ? hold - 1 : jump ? 26 : 0;
	if (--len < 0) {
		whim = (int)(random & 7);
		len = 10 + (int)((random >> 8) % 50);
	}
	if (whim == 2 && !hold) hold = 26;
	return (uint8_t)((whim == 0 ? C64_LEFT : whim == 1 ? 0 : C64_RIGHT) | (hold > 4 ? C64_UP : 0));
}

bool giana_game_demo(uint32_t random)
{
	return giana_game_frame(giana_game_stage() ? player(random) : titled > TITLE_FRAMES && (frame / 12 & 1) ? C64_FIRE : 0);
}

/* A stroke along one axis, p to q, cut at +-most: false: nothing is left. The other axis follows */
static bool cut(float *p, float *q, float *op, float *oq, float most)
{
	for (int end = 0; end < 2; end++) {
		for (float m = -most; m <= most; m += 2.0f * most) {
			const bool out = m > 0.0f ? *p > m : *p < m;

			if (out && (m > 0.0f ? *q > m - 0.02f : *q < 0.02f + m)) return false;   /* (nor a dot) */
			if (out) {
				*op += (*oq - *op) * (m - *p) / (*q - *p);
				*p = m;
			}
		}
		float *t = p;

		p = q; q = t;
		t = op; op = oq; oq = t;
	}
	return true;
}

void giana_game_draw(struct scope_dl *dl, bool demo, const char *press)
{
	char s[24];

	if (nshapes < 0) {
		if (mem[0xc807] == 1 && mem[0xc808] == 12 && mem[0xc809] == 12) {   /* ALL TIME GREATEST */
			scope_text(dl, "GAME OVER", 0.0f, 0.25f, 0.14f);
			snprintf(s, sizeof s, "SCORE %s", score);
			scope_text(dl, s, 0.0f, -0.02f, 0.1f);
			scope_text(dl, press, 0.0f, -0.3f, 0.08f);
		} else if (away < READY_FRAMES) {
			scope_text(dl, "GET READY", 0.0f, 0.0f, 0.12f);
		} else {
			scope_text(dl, "GIANA SISTERS", 0.0f, 0.12f, 0.14f);
			scope_text(dl, press, 0.0f, -0.2f, 0.08f);
		}
		return;
	}
	const bool scope = !(dl->round_r > 0.0f);

	scopegame_square(scope);   /* from the next frame on */
	if (scope) {   /* as large as on the tube, in a square that fits the scope's +-1 */
		scope_dl_gain(dl, SCOPE_SIZE_FULL / SCOPE_TUBE_R, SCOPE_SIZE_FULL / SCOPE_TUBE_R);
	}
	const float was = dl->bright;
	const float bright = nshapes > 250 ? 1.5f : 3.0f;   /* (fields of crystals: a little dimmer, but 50 Hz) */
	/* A centre can't lie beyond +-1 at the outputs. With the DG7-32's gain that is inside the round screen: what is
	   further out would pile up there, so the picture ends before */
	const float mx = SCOPE_SIZE_FULL / (dl->gain_x > 0.0f ? dl->gain_x : 1.0f) - fabsf(dl->ox);
	const float my = SCOPE_SIZE_FULL / (dl->gain_y > 0.0f ? dl->gain_y : 1.0f) - fabsf(dl->oy);

	for (int i = 0; i < nshapes; i++) {
		float v[4];

		memcpy(v, shapes[i].v, sizeof v);
		if (shapes[i].kind == SCOPEGAME_LINE ? !cut(&v[0], &v[2], &v[1], &v[3], mx) || !cut(&v[1], &v[3], &v[0], &v[2], my)
		                                     : fabsf(v[0]) > mx || fabsf(v[1]) > my) continue;

		/* The background: a third of the light. A line's path counts twice, out and back, an ellipse's once */
		dl->bright = shapes[i].part != SCOPEGAME_BACK ? bright : shapes[i].kind == SCOPEGAME_LINE ? 1.0f : 2.0f;
		if (shapes[i].kind == SCOPEGAME_LINE) scope_line(dl, v[0], v[1], v[2], v[3]);
		else if (v[2] > 0.0f && v[3] > 0.0f) scope_ellipse(dl, v[0], v[1], v[2], v[3], shapes[i].mask);
	}
	dl->bright = was;
	if (giana_game_title()) {    /* the title: what its two lines of text say */
		static const char *const by[] = {"WRITTEN BY ARMIN GESSERT", "ARTWORK M TRENZ", "SOUND C HUELSBECK"};

		scope_text(dl, press, 0.0f, 0.9f, 0.1f);
		scope_text(dl, by[frame / 150 % 3], 0.0f, -0.98f, 0.07f);
	} else if (demo) {
		scope_text(dl, press, 0.0f, 0.95f, 0.07f);
	}
	/* The time left, from 20 down: the status line isn't drawn, and when it runs out Giana dies. It blinks */
	const uint8_t *t = mem + 0xc800 + 40 + 35;
	if (!giana_game_title() && t[0] >= '0' && t[0] <= '2' && t[1] >= '0' && t[1] <= '9' && (t[0] - '0') * 10 + t[1] - '0' <= 20
	    && frame % 25 < 17) {
		char s2[3] = {(char)t[0], (char)t[1], 0};

		dl->bright = 4.0f;   /* (the game's shapes have 3) */
		scope_text(dl, s2, 0.62f, 0.78f, 0.2f);
		dl->bright = was;
	}
}
