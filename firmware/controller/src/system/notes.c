/* The notes on the server, see notes.h */
#include "notes.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "fetch.h"
#include "files.h"
#include "pico/stdlib.h"
#include "radio.h"
#include "settings.h"
#include "timesync.h"

#define QUIET_US 3000000   /* stepping through the scenes sends one note, not each */
#define AGAIN_US 5000000
#define TRIES 3

static enum { WAITS, ASKS, KNOWS } start;   /* the notes from before the start: still to ask, on their way, over */
static bool running, touched, sending;
static enum scene noted = SCENE_DIGITAL;
static uint32_t turn;               /* which fetch is ours: a scene that needs one takes it from us */
static uint64_t at;                 /* not before */
static int tries;
static bool changed;
static char text[128];              /* "scene COMICS\nstation 2 80s80s Depeche Mode\n" */

static void change(void)
{
	if (!running) return;
	touched = changed = true;
	tries = 0;
	at = time_us_64() + QUIET_US;
}

void notes_start(void) { running = true; }

void notes_scene(enum scene s)
{
	if (running && s != noted) {
		noted = s;
		change();
	}
}

void notes_station(void) { change(); }

static void read_notes(void)
{
	enum scene s = SCENE_COUNT;

	for (char *line = strtok(text, "\n"); line; line = strtok(NULL, "\n")) {
		if (!strncmp(line, "station ", 8)) {
			const int n = atoi(line + 8);
			const char *name = strchr(line + 8, ' ');   /* (an older clock's note: only the number) */
			if (n >= 0 && n < 256) radio_want(n, name ? name + 1 : "");
		}
		for (int i = 0; i < SCENE_COUNT && !strncmp(line, "scene ", 6); i++) if (!strcmp(scene_names[i], line + 6)) s = (enum scene)i;
	}
	if (s == SCENE_COUNT || s == SCENE_TEST || app_scene() != SCENE_DIGITAL || s == SCENE_DIGITAL) return;
	printf("notes: back to %s\n", scene_names[s]);
	noted = s;   /* no news for the server */
	app_set_scene(s, true);
}

/* Ours is over, one way or the other */
static void ended(bool ok)
{
	const char *why = ok ? "" : fetch_error();

	if (sending) {
		sending = false;
		if (!ok) {
			if (++tries < TRIES) changed = true;
			else printf("notes: not stored: %s\n", why);   /* lost: it doesn't matter */
		}
	} else {
		start = WAITS;
		if (ok) text[fetch_size()] = 0;
		if (ok || ++tries >= TRIES || !strncmp(why, "the server answered", 19)) {
			start = KNOWS;
			tries = 0;
		}
	}
	at = time_us_64() + AGAIN_US;
	fetch_stop();
	if (ok && start == KNOWS && !touched) {
		touched = true;
		read_notes();
	}
}

void notes_poll(void)
{
	if (sending || start == ASKS) {
		if (fetch_turn() != turn) {   /* the scene took it: again when that is done */
			if (sending) changed = true;
			else start = WAITS;
			sending = false;
			return;
		}
		const enum fetch_state s = fetch_poll();
		if (s != FETCH_BUSY) ended(s == FETCH_DONE);
		return;
	}
	if (!running || !files_any() || (start == KNOWS && !changed)) return;
	if (touched) start = KNOWS;   /* somebody chose a scene already: the old one is no news */
	if (time_us_64() < at || strcmp(timesync_state(), "CONNECTED") || fetch_poll() != FETCH_IDLE) return;
	if (start == WAITS) {
		start = ASKS;
		fetch_start(FILES_URL "state/clock", (uint8_t *)text, sizeof text - 1);
	} else {
		if (!changed) return;
		sending = true;
		changed = false;   /* (a new one meanwhile sets it again) */
		const int n = snprintf(text, sizeof text, "scene %s\nstation %d %s\n", scene_names[noted], settings.station, radio_station());
		fetch_put(FILES_URL "state/clock", (const uint8_t *)text, (uint32_t)n);
	}
	turn = fetch_turn();
}
