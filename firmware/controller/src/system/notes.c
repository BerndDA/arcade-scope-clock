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
#include "snes_tunes.h"
#include "sound.h"
#include "timesync.h"
#include "tunes.h"

#define QUIET_US 3000000   /* stepping through the scenes sends one note, not each */
#define AGAIN_US 5000000
#define TRIES 3

static enum { WAITS, ASKS, KNOWS } start;   /* the notes from before the start: still to ask, on their way, over */
static bool running, sending;
static bool heard;                  /* the server has said what it knows: without that nothing is stored, it would overwrite the rest */
static bool own_scene, own_station; /* chosen since the start: the notes from before are no news */
static unsigned own_options;        /* NOTE_..., the same */
static enum scene noted = SCENE_DIGITAL;
static uint32_t turn;               /* which fetch is ours: a scene that needs one takes it from us */
static uint64_t at;                 /* not before */
static int tries;
static bool changed;
static char text[256];              /* "scene COMICS\nstation 2 80s80s Depeche Mode\nhours 12\nsnes in order\n" */

static void change(void)
{
	if (!running) return;
	changed = true;
	if (!heard && start == KNOWS) start = WAITS;    /* it didn't answer then */
	tries = 0;
	at = time_us_64() + QUIET_US;
}

void notes_start(void) { running = true; }

void notes_scene(enum scene s)
{
	if (running && s != noted) {
		noted = s;
		own_scene = true;
		change();
	}
}

void notes_station(void) { own_station = true; change(); }
void notes_option(enum note_option o) { own_options |= o; change(); }

static void read_notes(void)
{
	enum scene s = SCENE_COUNT;

	for (char *line = strtok(text, "\n"); line; line = strtok(NULL, "\n")) {
		if (!strcmp(line, "snes in order") && !(own_options & NOTE_SNES)) snes_tunes_order(true);
		if (!strcmp(line, "tunes classics") && !(own_options & NOTE_TUNES)) tunes_choose(true);
		if (!strncmp(line, "hours ", 6) && !(own_options & NOTE_HOURS)) settings.h12 = !strcmp(line + 6, "12");
		if (!strcmp(line, "no chimes") && !(own_options & NOTE_CHIMES)) sound_set_chimes(false);
		if (!strncmp(line, "station ", 8) && !own_station) {
			const int n = atoi(line + 8);
			const char *name = strchr(line + 8, ' ');   /* (an older clock's note: only the number) */
			if (n >= 0 && n < 256) radio_want(n, name ? name + 1 : "");
		}
		for (int i = 0; i < SCENE_COUNT && !strncmp(line, "scene ", 6); i++) if (!strcmp(scene_names[i], line + 6)) s = (enum scene)i;
	}
	if (own_scene || s == SCENE_COUNT || s == SCENE_TEST || app_scene() != SCENE_DIGITAL || s == SCENE_DIGITAL) return;
	printf("notes: back to %s\n", scene_names[s]);
	noted = s;   /* no news for the server */
	app_set_scene(s, true);
}

/* Ours is over, one way or the other */
static void ended(bool ok)
{
	const char *why = ok ? "" : fetch_error();
	const bool asked = !sending;

	if (sending) {
		sending = false;
		if (!ok) {
			if (++tries < TRIES) changed = true;
			else printf("notes: not stored: %s\n", why);   /* lost: it doesn't matter */
		}
	} else {
		start = WAITS;
		if (ok) text[fetch_size()] = 0;
		heard = ok || !strcmp(why, "the server answered 404");  /* (none yet) */
		if (heard || ++tries >= TRIES) {
			start = KNOWS;
			tries = 0;
			if (!heard && changed) {
				changed = false;
				printf("notes: not stored: %s\n", why);
			}
		}
	}
	at = time_us_64() + AGAIN_US;
	fetch_stop();
	if (ok && asked) read_notes();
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
	if (time_us_64() < at || strcmp(timesync_state(), "CONNECTED") || fetch_poll() != FETCH_IDLE) return;
	if (start == WAITS) {
		start = ASKS;
		fetch_start(FILES_URL "state/clock", (uint8_t *)text, sizeof text - 1);
	} else {
		if (!changed) return;
		sending = true;
		changed = false;   /* (a new one meanwhile sets it again) */
		const int n = snprintf(text, sizeof text, "scene %s\nstation %d %s\nhours %d\n%s%s%s", scene_names[noted], settings.station, radio_station(),
		                       settings.h12 ? 12 : 24, sound_chimes() ? "" : "no chimes\n", snes_tunes_in_order() ? "snes in order\n" : "", tunes_classics() ? "tunes classics\n" : "");
		fetch_put(FILES_URL "state/clock", (const uint8_t *)text, (uint32_t)n);
	}
	turn = fetch_turn();
}
