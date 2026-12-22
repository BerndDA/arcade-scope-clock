/* The clock's own games as modes, see games.h */
#include "games.h"

#define DT 0.02f   /* the main loop's steady 50 Hz */

static void leave(void) {}
static void comics_enter(bool attract) { (void)attract; comic_reset(); }

/* They wait behind the menu */
#define UPDATE(game) \
	static void game##_step(bool paused, struct scope_input in, struct pad_state pad) \
	{ \
		(void)pad; \
		if (!paused) game##_update(DT, in); \
	}
UPDATE(core_guard)
UPDATE(runner)
UPDATE(ring_diver)
UPDATE(comic)
UPDATE(kiwi)

/* COMICS and KIWI: a few hundred bytes, not in the shared RAM (the comics' pack is set once, by files.c) */
const struct mode core_guard_mode = {.parts = MODE_CORE_GUARD, .enter = core_guard_reset, .leave = leave, .update = core_guard_step, .draw = core_guard_draw};
const struct mode runner_mode = {.parts = MODE_RUNNER, .enter = runner_reset, .leave = leave, .update = runner_step, .draw = runner_draw};
const struct mode ring_diver_mode = {.parts = MODE_RING_DIVER, .enter = ring_diver_reset, .leave = leave, .update = ring_diver_step, .draw = ring_diver_draw};
const struct mode comics_mode = {.enter = comics_enter, .leave = leave, .update = comic_step, .draw = comic_draw};
const struct mode kiwi_mode = {.enter = kiwi_reset, .leave = leave, .update = kiwi_step, .draw = kiwi_draw};
