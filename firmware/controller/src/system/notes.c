/* The notes on the server, see notes.h */
#include "notes.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "crazy.h"
#include "dac_menu.h"
#include "fetch.h"
#include "files.h"
#include "keep.h"
#include "pico/stdlib.h"
#include "radio.h"
#include "settings.h"
#include "sid_bus.h"
#include "snes_tunes.h"
#include "sound.h"
#include "timesync.h"
#include "tunes.h"

#define QUIET_US 3000000   /* stepping through the scenes sends one note, not each */
#define AGAIN_US 5000000
#define TRIES 3
#define ALONE_US 25000000  /* so long the stick's notes wait for the others', if the Wi-Fi isn't there */
#define LATER_US 20000000  /* after the last change, to the stick: for that the clock is silent for 3 s */

static enum { WAITS, ASKS, KNOWS } start;   /* the notes from before the start: still to ask, on their way, over */
static bool running, sending;
/* Three places, and each may be away or busy for a while: all are written, and the notes with the higher number are the newer ones */
enum { STICK, PAD, SERVER, PLACES };
static const char *const place_name[PLACES] = {"stick", "gamepad", "server"};
static int newest;                     /* whose notes are in text */
static int at_place;                   /* the one that is asked or written now */
static unsigned owed;               /* a bit for each that hasn't got the text yet */
static unsigned asked, got, none;   /* asking: a bit for each that was, that sent notes, that said it has none */
static uint32_t number;             /* of the newest notes seen or written: the time in seconds, so the clock needn't have read the others' */
static bool heard;                  /* the server has said what it knows: without that nothing is stored, it would overwrite the rest */
static bool own_scene, own_station; /* chosen since the start: the notes from before are no news */
static unsigned own_options;        /* NOTE_..., the same */
static enum scene noted = SCENE_DIGITAL;
static uint32_t turn;               /* which fetch is ours: a scene that needs one takes it from us */
static uint64_t at;                 /* not before */
static uint64_t changed_at;
static int tries, fails[PLACES];
static bool changed;
static char text[256], other[256];              /* "notes 1798444800\nscene COMICS\nstation 2 80s80s Depeche Mode\nhours 12\nvolume 7\nsnes in order\n" */

static void ask_again(void);
static void change(void)
{
	if (!running) return;
	changed = true;
	if (!heard && start == KNOWS) ask_again();      /* it didn't answer then */
	tries = 0;
	changed_at = time_us_64();
	at = changed_at + QUIET_US;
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
		if (!strcmp(line, "crazy sounds") && !(own_options & NOTE_CRAZY)) crazy_sounds(true);
		if (!strcmp(line, "radio led off") && !(own_options & NOTE_RADIO_LED)) dac_led(DAC_RADIO, false);
		if (!strcmp(line, "mod led off") && !(own_options & NOTE_MOD_LED)) dac_led(DAC_MOD, false);
		if (!strcmp(line, "game boy led off") && !(own_options & NOTE_GAMEBOY_LED)) dac_led(DAC_GAMEBOY, false);
		if (!strncmp(line, "volume ", 7) && !(own_options & NOTE_VOLUME)) sid_bus_set_volume(atoi(line + 7));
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

static bool online(void) { return !strcmp(timesync_state(), "CONNECTED"); }
static bool usable(int p) { return p == STICK ? keep_open() : online() && (p == PAD ? files_pad() : settings.server[0] != 0); }
static const char *url(int p)
{
	static char u[80];
	if (p == STICK) return KEEP_URL "state/clock";
	if (p == PAD) return FILES_PAD_URL "state/clock";
	snprintf(u, sizeof u, "http://%s/state/clock", settings.server);
	return u;
}
static uint32_t number_of(const char *t) { return strncmp(t, "notes ", 6) ? 0 : (uint32_t)strtoul(t + 6, NULL, 10); }

static void ask(int p)
{
	start = ASKS;
	at_place = p;
	asked |= 1u << p;
	fetch_start(url(p), (uint8_t *)other, sizeof other - 1);
	turn = fetch_turn();
}
/* From the start, or once more: but what the stick said still holds */
static void ask_again(void)
{
	start = WAITS;
	heard = false;
	asked &= (got | none) & 1u << STICK;
	none &= asked;
	if (!(got &= asked)) text[0] = 0;
}

/* All have been asked. If none sent notes, each has to say that it has none: the one that didn't answer may have them */
static void asked_all(void)
{
	heard = got || none == asked;
	if (!heard && ++tries < TRIES) {
		at = time_us_64() + AGAIN_US;
		ask_again();
		return;
	}
	start = KNOWS;
	tries = 0;
	if (!heard && changed) {
		changed = false;
		printf("notes: not stored: %s\n", fetch_error());
	}
	if (!got) return;
	printf("notes: from the %s\n", place_name[newest]);
	number = number_of(text);
	read_notes();
}

/* The next one to ask. First the stick: the clock has it after 3 s, the Wi-Fi later. Its notes wait for the others', which may
 * be newer, but not for a Wi-Fi that doesn't come */
static void asks(void)
{
	static uint64_t since;
	const bool others = settings.server[0] || files_pad();

	if (!asked) since = time_us_64();
	if (keep_expected() && !(asked & 1u << STICK)) {
		if (usable(STICK)) ask(STICK);
		return;
	}
	for (int p = PAD; p < PLACES; p++) {
		if (asked & 1u << p || !usable(p)) continue;
		ask(p);
		return;
	}
	if (asked && (online() || !others || !settings.ssid[0] || time_us_64() - since > ALONE_US)) asked_all();
}

/* Ours is over, one way or the other */
static void ended(bool ok)
{
	at = time_us_64();
	if (sending) {
		sending = false;
		if (ok) {
			owed &= ~(1u << at_place);
			fails[at_place] = 0;
		} else {
			at += AGAIN_US;
			if (++fails[at_place] >= TRIES) {
				printf("notes: not stored on the %s: %s\n", place_name[at_place], fetch_error());
				owed &= ~(1u << at_place);        /* with the next change again */
				fails[at_place] = 0;
			}
		}
		fetch_stop();
		return;
	}
	start = WAITS;
	if (ok && fetch_size()) {
		other[fetch_size()] = 0;
		if (!got || number_of(other) > number_of(text)) {
			strcpy(text, other);
			newest = at_place;
		}
		got |= 1u << at_place;
	} else if (ok || strstr(fetch_error(), "404")) {
		none |= 1u << at_place;
	} else if (at_place == STICK && !keep_expected()) {
		asked &= ~(1u << STICK);        /* there is no stick */
	}
	fetch_stop();
}

/* The next one that is owed the text and there now; a pad that isn't gets it when it comes */
static int next_owed(void)
{
	for (int p = 0; p < PLACES; p++) if (owed & 1u << p && usable(p)) return p;
	return -1;
}

bool notes_want_stick(void)
{
	if (!running || !keep_expected()) return false;
	if (sending || start == ASKS) return at_place == STICK;
	if (start == WAITS) return !(asked & 1u << STICK) && time_us_64() >= at;
	return heard && !changed && owed & 1u << STICK && time_us_64() >= at && time_us_64() - changed_at > LATER_US;
}

void notes_poll(void)
{
	if (sending || start == ASKS) {
		if (fetch_turn() != turn) {   /* the scene took it: again when that is done */
			if (!sending) {
				start = WAITS;
				asked &= ~(1u << at_place);
			}
			sending = false;
			return;
		}
		const enum fetch_state s = fetch_poll();
		if (s != FETCH_BUSY) ended(s == FETCH_DONE);
		return;
	}
	if (!running || (start == KNOWS && !changed && next_owed() < 0)) return;
	if (time_us_64() < at || fetch_poll() != FETCH_IDLE) return;
	if (start == WAITS) {
		asks();
		return;
	}
	if (changed) {                    /* (a new one meanwhile sets it again) */
		const uint32_t now = clock_seconds();
		number = now > number ? now : number + 1;
		changed = false;
		owed = 1u << STICK | 1u << PAD | 1u << SERVER;
		memset(fails, 0, sizeof fails);
		char loud[16] = "";             /* the loudest: not said, as it is the start's */
		if (sid_bus_volume() != SID_BUS_LOUDEST) snprintf(loud, sizeof loud, "volume %d\n", sid_bus_volume());
		snprintf(text, sizeof text, "notes %lu\nscene %s\nstation %d %s\nhours %d\n%s%s%s%s%s%s%s%s", (unsigned long)number, scene_names[noted], settings.station, radio_station(),
		         settings.h12 ? 12 : 24, loud, sound_chimes() ? "" : "no chimes\n", crazy_sounds_on() ? "crazy sounds\n" : "", snes_tunes_in_order() ? "snes in order\n" : "", tunes_classics() ? "tunes classics\n" : "", dac_led_on(DAC_RADIO) ? "" : "radio led off\n", dac_led_on(DAC_MOD) ? "" : "mod led off\n", dac_led_on(DAC_GAMEBOY) ? "" : "game boy led off\n");
	}
	at_place = next_owed();
	if (at_place < 0) return;
	sending = true;
	fetch_put(url(at_place), (const uint8_t *)text, (uint32_t)strlen(text));
	turn = fetch_turn();
}
