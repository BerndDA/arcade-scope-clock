/* CRAZY CLOCK, see crazy_scene.h */
#include "crazy_scene.h"

#include <stdio.h>
#include <string.h>

#include "clock_menu.h"
#include "crazy.h"
#include "files.h"
#include "hardware/timer.h"
#include "remote.h"
#include "script.h"
#include "timesync.h"

#define LOOK_US  600000000ull   /* the server's list again (the stick's isn't read twice), */
#define AGAIN_US 120000000ull   /* and if it wasn't to be had */

static uint64_t look_at;        /* 0: the list is on its way, or here */
static bool looking;
static int asked, said, sorry;  /* the act that is fetched, -1: none; the acts whose names, whose mistakes were printed */
static uint32_t slowest, start; /* us: an update with its draw; the start of an act */

/* stick: it is asked first, once a visit: 4 s without the SID, and nobody changes what is on it meanwhile */
static void look(bool stick)
{
	mode_ram(MODE_REMOTE | MODE_REMOTE_BUF);
	remote_start("acts", false, 0, NULL, 0);
	if (stick) remote_sessions(0);
	looking = true;
	asked = -1;
	look_at = time_us_64() + LOOK_US;
}

static void enter(bool attract)
{
	(void)attract;
	crazy_reset();
	said = sorry = 0;
	slowest = start = 0;
	look(true);
}
static void leave(void)
{
	remote_stop();
	looking = false;
}

/* An act's name: its first line, "-- name: what happens" */
static void name_of(const char *text, uint32_t size, char *s, size_t n)
{
	uint32_t i = 0, k = 0;
	while (i < size && (text[i] == '-' || text[i] == ' ')) i++;
	while (i < size && k + 1 < n && text[i] >= ' ' && text[i] <= '~' && text[i] != ':') s[k++] = text[i++];
	s[k] = 0;
}

static void further(void)
{
	if (looking) {
		remote_poll();
		if (remote_state() == REMOTE_FAILED) {     /* no server, or it has none: the built-in ones will do */
			remote_stop();
			looking = false;
			look_at = time_us_64() + AGAIN_US;
		}
	}
	if (time_us_64() >= look_at && crazy_wanted() < 0 && files_any() && !remote_by_stick()) {
		remote_stop();
		look(false);
	}
	crazy_more(remote_listed() ? remote_count() : 0);
	const int want = crazy_wanted();
	if (want < 0) {
		asked = -1;
		return;
	}
	if (!remote_listed()) {
		crazy_give(NULL, NULL, 0);
		return;
	}
	if (asked != want) {
		asked = want;
		if (remote_place() != want) remote_step(want - remote_place());
	}
	uint32_t size;
	const uint8_t *text = remote_state() == REMOTE_READY && remote_place() == want ? remote_file(&size) : NULL;
	if (!text) return;
	char name[32];
	name_of((const char *)text, size, name, sizeof name);
	const uint32_t from = time_us_32();
	crazy_give(name, (const char *)text, size);
	start = time_us_32() - from;
}

static void mistake(void)
{
	if (!*crazy_error() || sorry == crazy_count()) return;
	sorry = crazy_count();
	printf("act: %s: %s\n", crazy_name(), crazy_error());
}

static uint32_t updated;
static void update(bool paused, struct scope_input in, struct pad_state pad)
{
	(void)pad;
	updated = 0;
	further();
	if (paused) return;
	struct scope_time t;
	clock_now(&t);
	const uint32_t from = time_us_32();
	const int count = crazy_count();
	crazy_update(0.02f, &t, in);
	updated = time_us_32() - from;
	if (crazy_count() != count) {   /* with a start in it */
		start = updated;
		updated = 0;
	}
	if (said != crazy_count()) {
		said = crazy_count();
		printf("act: %s\n", crazy_name());
	}
	mistake();
}

static void draw(struct scope_dl *dl)
{
	struct scope_time t;
	clock_now(&t);
	const uint32_t from = time_us_32();
	crazy_draw(dl, &t);
	const uint32_t took = time_us_32() - from + updated;
	if (took > slowest) slowest = took;
	mistake();
}

static const char *stats(void)
{
	static char s[200];
	int steps, bytes;
	script_cost(&steps, &bytes);
	snprintf(s, sizeof s, "%d acts from %s; slowest frame %lu us, the act's start %lu us, %d steps, %d bytes, stack %d", remote_listed() ? remote_count() : 0, files_name(),
	         (unsigned long)slowest, (unsigned long)start, steps, bytes, script_stack());
	slowest = 0;
	return s;
}

const struct mode crazy_mode = {.parts = MODE_CRAZY | MODE_REMOTE | MODE_REMOTE_BUF, .enter = enter, .leave = leave, .update = update, .draw = draw, .stats = stats, .menu = &clock_menu};
