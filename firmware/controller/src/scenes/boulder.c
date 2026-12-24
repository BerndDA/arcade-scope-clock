/* BOULDER DASH, see boulder.h. The way of boulder.c */
#include "boulder.h"

#include <stdio.h>
#include <string.h>

#include "boulder_game.h"
#include "c64.h"
#include "c64load.h"
#include "pico/stdlib.h"
#include "roms.h"
#include "settings.h"
#include "sid_bus.h"
#include "sound.h"
#include "viewer.h"

#define LEAD_US 25000        /* the sound is so far behind the emulator, as in SID TUNES */
#define FRAME_US 20000       /* the main loop's; the C64's is 19,950, so the game runs 0.25 % slower */
#define FRAME_CYCLES 19656
#define PAL_HZ 985248
#define GIVE_UP_FRAMES 50    /* B held for a second */

static bool entered, stopped, demo, quiet;
static int held_b;
static bool was_zoom;
static int zoom;             /* kept from game to game; the game's own is in the modes' shared RAM */
static uint64_t start_us;    /* when this frame's SID writes begin */

static struct { uint32_t n, sum, max, over; } took;

/* From the server, in the shared RAM as long as the scene lasts */
static const struct c64_state *state;
static bool silent;          /* entered as a demo */

bool boulder_there(void) { return roms_there(ROM_C64, "BOULDER"); }

static void hush(void)
{
	sid_bus_flush();
	viewer_sid_reset();
}

/* The title. The demo leaves the SID to the clock's own sounds */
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
	start_us = time_us_64() + LEAD_US;
	stopped = !boulder_game_start(state);
	start_us = 0;   /* the next frame begins LEAD_US from its start, not a frame later */
}

/* The game is here */
static void run(bool attract)
{
	entered = true;
	demo = true;   /* (the clock has the SID so far) */
	memset(&took, 0, sizeof took);
	while (boulder_game_zoom() != zoom) {}
	begin(attract);
}

static void enter(bool attract)
{
	entered = false;
	silent = attract;
	c64_load_game("BOULDER", MODE_C64 | MODE_BOULDER);
}

static void leave(void)
{
	roms_stop();
	if (!entered) return;
	entered = false;
	c64_reset();
	if (!demo) {
		hush();
		sound_resume();
	}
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

static void update(bool paused, struct scope_input in, struct pad_state pad)
{
	if (!entered) {
		if (!(state = c64_load_poll(0))) return;
		run(silent);
	}
	if (stopped) return;
	if (paused) {
		if (!quiet && !demo) hush();   /* no note hangs behind the menu */
		quiet = true;
		return;
	}
	if (quiet) {
		quiet = false;
		start_us = time_us_64() + LEAD_US;
		if (!demo) sid_bus_model(settings.sid_auto ? false : settings.sid8580);   /* the menu may have changed it */
		if (!demo) for (int i = 0; i <= 0x18; i++) sid((uint8_t)i, c64_sid_regs()[i], 0);
		start_us = 0;
	}

	const bool z = pad.buttons & PAD_VOLUME;

	if (z && !was_zoom && !demo) zoom = boulder_game_zoom();
	was_zoom = z;
	if (demo && in.fire) {
		begin(false);
		return;
	}
	if (demo ? boulder_game_demo_over() : boulder_game_idle()) {
		begin(true);
		return;
	}

	const uint64_t now = time_us_64();
	start_us += FRAME_US;
	if (start_us < now + 2000 || start_us > now + 2 * LEAD_US) start_us = now + LEAD_US;   /* after a delay */
	/* (in.fire is up on the pad, too: here only A, or the console's key) */
	const bool b = pad.buttons & PAD_B, grab = pad.buttons & PAD_A || (in.fire && !pad.up && !b);

	held_b = b && !demo ? held_b + 1 : 0;
	if (!(demo ? boulder_game_demo()
	           : boulder_game_play(in.left, in.right, pad.up, pad.down, grab, held_b == GIVE_UP_FRAMES))) {
		printf("boulder: the C64 stopped at $%04x; from the start\n", c64_pc());
		begin(demo);
		return;
	}
	const uint32_t us = (uint32_t)(time_us_64() - now);
	took.n++;
	took.sum += us;
	if (us > took.max) took.max = us;
	if (us > 17000) took.over++;
}

static void draw(struct scope_dl *dl)
{
	if (!entered || stopped) {
		c64_load_draw(dl, "BOULDER DASH");
		return;
	}
	boulder_game_draw(dl, demo, "PRESS A");
}

static const char *stats(void)
{
	static char s[100];

	snprintf(s, sizeof s, "a frame takes %lu us, at most %lu, %lu of %lu over 17 ms",
	         (unsigned long)(took.n ? took.sum / took.n : 0), (unsigned long)took.max, (unsigned long)took.over,
	         (unsigned long)took.n);
	memset(&took, 0, sizeof took);
	return s;
}

const struct mode boulder_mode = {
	.parts = MODE_C64 | MODE_BOULDER,
	.there = boulder_there,
	.enter = enter,
	.leave = leave,
	.update = update,
	.draw = draw,
	.sid = sid,
	.stats = stats,
};
