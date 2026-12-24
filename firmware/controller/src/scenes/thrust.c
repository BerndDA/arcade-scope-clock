/* THRUST, see thrust.h. The game as boulder.c, the picture as gameboy_scene.c's */
#include "thrust.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "beam.h"
#include "c64.h"
#include "c64load.h"
#include "c64pic.h"
#include "pico/stdlib.h"
#include "roms.h"
#include "settings.h"
#include "sid_bus.h"
#include "sound.h"
#include "thrust_game.h"
#include "vfill.h"
#include "video.h"
#include "viewer.h"

_Static_assert(C64PIC_STEPS == VF_STEPS && C64PIC_H <= VF_ORBIT_MAX, "the picture as a video frame");

#define FRAMES 3             /* one on the screen, one waiting, one being drawn */
#define PHASE (-1.2f)        /* GAME BOY's: set on the HM 412 */
#define LINE_E 0.392699f     /* an ellipse's half height, in lines' pitches: evenly spaced (GBR_LINE_E) */
#define LEAD_US 25000        /* the sound is so far behind the emulator, as in SID TUNES */
#define FRAME_US 20000       /* the main loop's; the C64's is 19,950, so the game runs 0.25 % slower */
#define FRAME_CYCLES 19656
#define PAL_HZ 985248
#define IDLE_FRAMES 3000     /* a minute without a button at the title: silent */

static bool entered, stopped, demo, on;
static int idle;
static uint64_t start_us;    /* when this frame's SID writes begin */
static struct vframe frames[FRAMES];
static struct vframe *last, *drawing;
static struct c64pic_tables *tables;
static unsigned frame_no;
static struct { uint32_t n, sum, max, over, drawn, picture; } took;

/* From the server, in the shared RAM as long as the scene lasts */
static const struct c64_state *state;
static bool silent;          /* entered as a demo */

bool thrust_there(void) { return roms_there(ROM_C64, "THRUST"); }
bool thrust_playing(void) { return on; }

/* ---- the picture */

/* Where it goes: on the tube its corners on the round edge (less the drift), on a scope its width, and the
 * burn-in drift, as gameboy_scene.c's */
static void place(struct vframe *f)
{
	const bool tube = settings.round;
	const float gx = tube ? SCOPE_TUBE_GAIN_X : 1.0f, gy = tube ? SCOPE_TUBE_GAIN_Y : 1.0f;
	/* (a scope: as wide as a size goes, less high than its screen then) */
	const float hh = tube ? (SCOPE_TUBE_R - 0.04f) / sqrtf(1.0f + C64PIC_ASPECT * C64PIC_ASPECT) : SCOPE_SIZE_FULL / C64PIC_ASPECT;
	const uint64_t ms = time_us_64() / 1000;

	f->a = hh * C64PIC_ASPECT * gx;
	f->b = hh * gy;
	f->c = 2.0f * LINE_E / (float)C64PIC_H * f->b;
	f->ox = settings.drift ? 0.03f * gx * sinf((float)(ms % 609469u) * (6.2831853f / 609469.0f)) : 0.0f;
	f->oy = settings.drift ? 0.03f * gy * sinf((float)(ms % 823097u) * (6.2831853f / 823097.0f) + 1.0f) : 0.0f;
	video_edge(f);
}

/* The emulator's: the beam starts a line */
static void line(int l)
{
	const int y = l - C64PIC_TOP;
	uint8_t dots[C64PIC_DOTS];

	if (!on || y < 0 || y >= C64PIC_H) return;
	if (y == 0) {
		drawing = NULL;
		frame_no++;
		for (int i = 0; i < FRAMES && !drawing; i++)
			if (&frames[i] != last && !beam_video_busy(&frames[i])) drawing = &frames[i];
	}
	if (!drawing) return;
	const uint32_t t0 = time_us_32();
	c64pic_dots(thrust_game_ram(), y, dots);
	c64pic_line(tables, dots, y, frame_no, (uint32_t *)(uintptr_t)(drawing->bits + y * C64PIC_ROW));
	took.picture += time_us_32() - t0;
	if (y == C64PIC_H - 1) {
		place(drawing);
		last = drawing;          /* before the output gets it */
		beam_video_show(drawing);
		drawing = NULL;
		took.drawn++;
	}
}

/* The lists' memory is ours: the frames and the tables */
static void picture_on(void)
{
	size_t size;
	uint8_t *at = beam_video_start(&size);

	_Static_assert(FRAMES * C64PIC_BYTES + sizeof(struct c64pic_tables) <= 60000, "in the lists' memory");
	memset(at, 0, FRAMES * C64PIC_BYTES);
	for (int i = 0; i < FRAMES; i++) {
		frames[i] = (struct vframe){.n = C64PIC_H, .steps = VF_STEPS, .lines = true, .bits = at};
		at += C64PIC_BYTES;
	}
	tables = (struct c64pic_tables *)(void *)at;
	c64pic_init(tables, PHASE);
	last = drawing = NULL;
	on = true;
}

static void picture_off(void)
{
	if (!on) return;
	on = false;
	drawing = NULL;
	beam_video_stop();
}

/* ---- the sound */

static void hush(void)
{
	sid_bus_flush();
	viewer_sid_reset();
}

static bool sid(uint8_t reg, uint8_t val, uint32_t cycle)
{
	if (!entered) return false;
	if (demo) return true;
	const uint32_t due = (uint32_t)start_us + cycle * (FRAME_US / 8) / (FRAME_CYCLES / 8);
	sid_bus_queue(due, reg, val);
	viewer_sid(due, reg, val, PAL_HZ);
	return true;
}

/* As it was, after the menu or the silence */
static void sid_again(void)
{
	start_us = time_us_64() + LEAD_US;
	if (demo) return;
	sid_bus_model(settings.sid_auto ? false : settings.sid8580);   /* the menu may have changed it */
	for (int i = 0; i <= 0x18; i++) sid((uint8_t)i, c64_sid_regs()[i], 0);
	start_us = 0;   /* the next frame begins LEAD_US from its start, not a frame later */
}

/* The demo leaves the SID to the clock's own sounds */
static void set_demo(bool d)
{
	if (d == demo) return;
	if (d) {
		hush();
		sound_resume();
	} else {
		sound_pause();
		hush();
	}
	demo = d;
	idle = 0;
	sid_again();
}

/* ---- the scene */

static void begin(void)
{
	idle = 0;
	start_us = time_us_64() + LEAD_US;
	stopped = !thrust_game_start(state, line);
	start_us = 0;   /* the next frame begins LEAD_US from its start, not a frame later */
}

/* The game is here */
static void run(bool attract)
{
	entered = true;
	demo = true;   /* (the clock has the SID so far) */
	memset(&took, 0, sizeof took);
	begin();
	if (!attract) set_demo(false);
}

static void enter(bool attract)
{
	on = entered = false;
	silent = attract;
	c64_load_game("THRUST", MODE_C64);
}

static void leave(void)
{
	roms_stop();
	picture_off();
	if (!entered) return;
	entered = false;
	c64_reset();
	if (!demo) {
		hush();
		sound_resume();
	}
}

static void update(bool paused, struct scope_input in, struct pad_state pad)
{
	if (!entered) {
		if (!(state = c64_load_poll(0))) return;
		run(silent);
	}
	if (stopped) return;
	if (paused) {
		if (on && !demo) hush();   /* no note hangs behind the menu */
		picture_off();
		return;
	}
	if (!on) {
		picture_on();
		sid_again();
	}

	const bool a = pad.buttons & PAD_A, b = pad.buttons & PAD_B;
	const bool any = in.fire || in.left || in.right || pad.down;

	idle = any ? 0 : idle + 1;
	if (demo && in.fire) set_demo(false);
	else if (!demo && idle >= IDLE_FRAMES && thrust_game_title()) set_demo(true);

	const uint64_t now = time_us_64();
	start_us += FRAME_US;
	if (start_us < now + 2000 || start_us > now + 2 * LEAD_US) start_us = now + LEAD_US;   /* after a delay */
	/* (in.fire is A, B and up on the pad: what is left is the console's key) */
	const struct thrust_keys k = {
		.left = in.left, .right = in.right,
		.thrust = a || pad.up || (in.fire && !b),
		.fire = b,
		.shield = pad.down && !demo,
		.start = in.fire,
	};
	if (!thrust_game_frame(k)) {
		printf("thrust: the C64 stopped at $%04x; from the start\n", c64_pc());
		begin();
		return;
	}
	const uint32_t us = (uint32_t)(time_us_64() - now);
	took.n++;
	took.sum += us;
	if (us > took.max) took.max = us;
	if (us > 17000) took.over++;
}

/* Only until the game is here: its picture isn't a list */
static void draw(struct scope_dl *dl)
{
	if (entered && !stopped) return;
	c64_load_draw(dl, "THRUST");
}

static const char *stats(void)
{
	static char s[120];

	snprintf(s, sizeof s, "a frame takes %lu us, at most %lu, %lu of %lu over 17 ms; %lu pictures, %lu us each",
	         (unsigned long)(took.n ? took.sum / took.n : 0), (unsigned long)took.max, (unsigned long)took.over,
	         (unsigned long)took.n, (unsigned long)took.drawn,
	         (unsigned long)(took.drawn ? took.picture / took.drawn : 0));
	memset(&took, 0, sizeof took);
	return s;
}

const struct mode thrust_mode = {
	.parts = MODE_C64,
	.there = thrust_there,
	.enter = enter,
	.leave = leave,
	.update = update,
	.draw = draw,
	.sid = sid,
	.stats = stats,
};
