/* GIANA SISTERS, see giana.h */
#include "giana.h"

#include <stdio.h>
#include <string.h>

#include "c64.h"
#include "hardware/flash.h"
#include "pico/rand.h"
#include "pico/stdlib.h"
#include "scopegame.h"
#include "settings.h"
#include "sid_bus.h"
#include "sound.h"
#include "viewer.h"

#define LEAD_US 25000        /* the sound is so far behind the emulator, as in SID TUNES */
#define FRAME_US 20000       /* the main loop's; the C64's is 19,950, so the game runs 0.25 % slower */
#define FRAME_CYCLES 19656
#define PAL_HZ 985248
#define IDLE_FRAMES 3000     /* a minute without a button: it plays itself again */
#define READY_FRAMES 150     /* a stage takes 1.5 to 2 s to appear; longer: the title */

static bool entered, stopped, demo, quiet;
static uint8_t *mem;         /* the C64's RAM */
static scopegame_state_t st; /* 16 KB: what the picture is made from, taken as the beam passes */
static scopegame_shape_t shapes[SCOPEGAME_MAX];
static int nshapes;          /* -1: not in a stage */
static int away;             /* frames since the last stage */
static char score[8];
static uint64_t start_us;    /* when this frame's SID writes begin */
static uint32_t frame, idle;

static struct { uint32_t n, sum, max, shapes_max, over; } took;

static const struct c64_state *state(void) { return (const struct c64_state *)(XIP_BASE + GIANA_OFFSET); }

bool giana_there(void) { return memcmp(state()->magic, "C64GAME2", 8) == 0; }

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

static void hush(void)
{
	sid_bus_flush();
	viewer_sid_reset();
}

/* From the start of stage 1, with three lives. The demo leaves the SID to the clock's own sounds */
static void begin(bool as_demo)
{
	if (as_demo && !demo) {
		hush();
		sound_resume();
	} else if (!as_demo) {
		sound_pause();
		hush();
		sid_bus_model(settings.sid_auto ? false : settings.sid8580);
	}
	demo = as_demo;
	quiet = false;
	mem = c64_reset();
	memcpy(mem, state() + 1, 65536);
	start_us = time_us_64() + LEAD_US;
	c64_on_line(line);
	stopped = !c64_game_start(state());
	nshapes = -1;
	away = 0;
	idle = 0;
	snprintf(score, sizeof score, "000000");
}

void giana_enter(bool attract)
{
	if (!giana_there()) {
		printf("giana: no game in the flash (make giana)\n");
		return;
	}
	entered = true;
	demo = true;   /* (the clock has the SID so far) */
	memset(&took, 0, sizeof took);
	begin(attract);
}

void giana_leave(void)
{
	if (!entered) return;
	entered = false;
	c64_reset();
	if (!demo) {
		hush();
		sound_resume();
	}
}

bool giana_sid(uint8_t reg, uint8_t val, uint32_t cycle)
{
	if (!entered) return false;
	if (demo) return true;
	const uint32_t due = (uint32_t)start_us + cycle * (FRAME_US / 8) / (FRAME_CYCLES / 8);
	sid_bus_queue(due, reg, val);
	viewer_sid(due, reg, val, PAL_HZ);
	return true;
}

static int at_char(int x, int y) { return x >= 0 && x < 40 && y >= 0 && y < 25 ? mem[0xc800 + 40 * y + x] : 0; }

/* The demo's player: to the right, a jump where something is in the way, and whims */
static uint8_t player(void)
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
		const uint32_t r = get_rand_32();

		whim = (int)(r & 7);
		len = 10 + (int)((r >> 8) % 50);
	}
	if (whim == 2 && !hold) hold = 26;
	return (uint8_t)((whim == 0 ? C64_LEFT : whim == 1 ? 0 : C64_RIGHT) | (hold > 4 ? C64_UP : 0));
}

void giana_update(bool paused, struct scope_input in, struct pad_state pad)
{
	if (!entered || stopped) return;
	if (paused) {
		if (!quiet && !demo) hush();   /* no note hangs behind the menu */
		quiet = true;
		return;
	}
	if (quiet) {
		quiet = false;
		start_us = time_us_64() + LEAD_US;
		if (!demo) for (int i = 0; i <= 0x18; i++) giana_sid((uint8_t)i, c64_sid_regs()[i], 0);
	}

	const bool b = pad.buttons & PAD_B, jump = in.fire && (!b || pad.up || (pad.buttons & PAD_A));
	const bool stage = mem[0xc800 + 61] == '0';   /* the lives in the status line */
	uint8_t j;

	if (demo && in.fire) {
		begin(false);
		return;
	}
	if (demo) {
		if (away > READY_FRAMES) begin(true);   /* its game is over */
		j = stage ? player() : 0;
	} else {
		idle = in.left || in.right || in.fire || pad.down ? 0 : idle + 1;
		if (idle > IDLE_FRAMES) {
			begin(true);
			return;
		}
		j = (uint8_t)(in.left * C64_LEFT | in.right * C64_RIGHT | pad.down * C64_DOWN);
		if (stage) j |= (uint8_t)(jump * C64_UP | (in.fire && b) * C64_FIRE);
		else if (in.fire) j = C64_FIRE;
		/* A high score asks for a name at the keyboard: it gets one */
		if (!stage && frame % 10 == 0) c64_key((uint8_t)"CLOCK\r"[frame / 10 % 6]);
	}

	const uint64_t now = time_us_64();
	start_us += FRAME_US;
	if (start_us < now + 2000 || start_us > now + 2 * LEAD_US) start_us = now + LEAD_US;   /* after a delay */
	if (!c64_game_frame(j)) {
		printf("giana: the C64 stopped at $%04x; from the start\n", c64_pc());
		begin(demo);
		return;
	}
	const uint32_t us = (uint32_t)(time_us_64() - now);
	took.n++;
	took.sum += us;
	if (us > took.max) took.max = us;
	if (us > 17000) took.over++;
	if (nshapes > 0 && (uint32_t)nshapes > took.shapes_max) took.shapes_max = (uint32_t)nshapes;
	frame++;
	away = nshapes < 0 ? away + 1 : 0;
	if (nshapes >= 0) for (int i = 0; i < 6; i++) {
		const uint8_t c = mem[0xc800 + 42 + i];

		if (c >= '0' && c <= '9') score[i] = (char)c;
	}
}

void giana_draw(struct scope_dl *dl)
{
	char s[24];

	if (!entered || stopped) {
		scope_text(dl, "NO GAME", 0.0f, 0.12f, 0.12f);
		scope_text(dl, "MAKE GIANA", 0.0f, -0.12f, 0.09f);
		return;
	}
	if (nshapes < 0) {
		if (mem[0xc807] == 1 && mem[0xc808] == 12 && mem[0xc809] == 12) {   /* ALL TIME GREATEST */
			scope_text(dl, "GAME OVER", 0.0f, 0.25f, 0.14f);
			snprintf(s, sizeof s, "SCORE %s", score);
			scope_text(dl, s, 0.0f, -0.02f, 0.1f);
			scope_text(dl, "PRESS A", 0.0f, -0.3f, 0.08f);
		} else if (away < READY_FRAMES) {
			scope_text(dl, "GET READY", 0.0f, 0.0f, 0.12f);
		} else {
			scope_text(dl, "GIANA SISTERS", 0.0f, 0.12f, 0.14f);
			scope_text(dl, "PRESS A", 0.0f, -0.2f, 0.08f);
		}
		return;
	}
	if (!(dl->round_r > 0.0f)) {   /* a scope: the round picture made to fit its +-1 */
		scope_dl_round(dl, SCOPE_TUBE_R);
		scope_dl_gain(dl, SCOPE_SIZE_FULL / SCOPE_TUBE_R, SCOPE_SIZE_FULL / SCOPE_TUBE_R);
	}
	const float was = dl->bright;
	const float bright = nshapes > 250 ? 1.5f : 3.0f;   /* (fields of crystals: a little dimmer, but 50 Hz) */
	for (int i = 0; i < nshapes; i++) {
		const float *v = shapes[i].v;

		/* The background: a third of the light. A line's path counts twice, out and back, an ellipse's once */
		dl->bright = shapes[i].part != SCOPEGAME_BACK ? bright : shapes[i].kind == SCOPEGAME_LINE ? 1.0f : 2.0f;
		if (shapes[i].kind == SCOPEGAME_LINE) scope_line(dl, v[0], v[1], v[2], v[3]);
		else if (v[2] > 0.0f && v[3] > 0.0f) scope_ellipse(dl, v[0], v[1], v[2], v[3], shapes[i].mask);
	}
	dl->bright = was;
	if (demo) scope_text(dl, "PRESS A", 0.0f, 0.95f, 0.07f);
}

const char *giana_stats(void)
{
	static char s[120];

	snprintf(s, sizeof s, "a frame takes %lu us, at most %lu, %lu of %lu over 17 ms; at most %lu shapes",
	         (unsigned long)(took.n ? took.sum / took.n : 0), (unsigned long)took.max, (unsigned long)took.over,
	         (unsigned long)took.n, (unsigned long)took.shapes_max);
	memset(&took, 0, sizeof took);
	return s;
}
