/* WEATHER, see weather_scene.h */
#include "weather_scene.h"

#include <stdio.h>
#include <string.h>

#include "fetch.h"
#include "pad.h"
#include "pico/stdlib.h"
#include "settings.h"
#include "timesync.h"

#define NEW_US (15 * 60 * 1000000ull)        /* the service has a new one every quarter of an hour */
#define AGAIN_US (10 * 1000000ull)           /* after an error */
#define OLD_US (3 * 3600 * 1000000ull)       /* without a new one it isn't shown any longer */

/* Not in the shared RAM: after another scene it is there again at once */
static struct scope_weather weather;
static bool known;
static uint64_t since;                       /* when it came */
static uint64_t at;                          /* the next try */
static char text[160];
static bool busy, carded;
static uint32_t turn;                        /* which fetch is ours: the notes' or the lists' may take it */
static char error[48];
static float t;

bool weather_read(const char *s, struct scope_weather *w)
{
	struct scope_weather n = {0};
	int night, used = 0;

	if (sscanf(s, "WEATHER1 now %d %d %d%n", &n.temp, &n.code, &night, &used) != 3) return false;
	n.night = night != 0;
	for (int i = 0; i < SCOPE_WEATHER_DAYS; i++) {
		int k = 0;
		s += used;
		if (sscanf(s, " day %d %d %d %d%n", &n.day[i].wday, &n.day[i].code, &n.day[i].high, &n.day[i].low, &k) != 4) return false;
		if (n.day[i].wday < 0 || n.day[i].wday > 6) return false;
		used = k;
	}
	*w = n;
	return true;
}

static bool there(void) { return known && time_us_64() - since < OLD_US; }

/* The pad's card: the picture, once it is there */
static void card(void)
{
	if (there()) pad_picture_later(0);
	else pad_picture_none();
	pad_card_begin();
	pad_card_line('K', "WEATHER");
	pad_card_line('T', "Now and the next three days");
	if (!there()) pad_card_line('X', "From the server: make serve in firmware/controller on the Mac, with the place in server/weather.txt, and @server here.");
	pad_card_line('S', "Weather data by Open-Meteo.com (CC BY 4.0)");
	pad_card_line('H', "START: next scene   MENU or SELECT: the menu");
	pad_card_send();
	carded = there();
}

static void enter(bool attract)
{
	(void)attract;
	busy = carded = false;
	error[0] = 0;
	t = 0.0f;
	at = there() ? since + NEW_US : 0;
}

static void leave(void)
{
	if (busy && fetch_turn() == turn) fetch_stop();
	busy = false;
}

static void ended(bool ok)
{
	const uint64_t now = time_us_64();
	char was[sizeof error];

	strcpy(was, error);
	at = now + AGAIN_US;
	if (ok) {
		text[fetch_size()] = 0;
		if (weather_read(text, &weather)) {
			known = true;
			since = now;
			at = now + NEW_US;
			error[0] = 0;
			carded = false;   /* the new picture */
		} else {
			snprintf(error, sizeof error, "NOT A FORECAST");
		}
	} else if (!strcmp(fetch_error(), "the server answered 404")) {
		snprintf(error, sizeof error, "NO PLACE: SEE MAKE SERVE");
	} else if (!strcmp(fetch_error(), "the server answered 503")) {
		snprintf(error, sizeof error, "NO FORECAST, TRYING AGAIN");
	} else {
		snprintf(error, sizeof error, "%s", fetch_error());
	}
	if (error[0] && strcmp(error, was)) printf("weather: %s\n", error);
	fetch_stop();
}

static void update(bool paused, struct scope_input in, struct pad_state pad)
{
	(void)in;
	(void)pad;
	t += 0.02f;
	if (t >= SCOPE_WEATHER_LOOP) t -= SCOPE_WEATHER_LOOP;
	if (busy) {
		if (fetch_turn() != turn) {
			busy = false;   /* another took it: again when that is done */
		} else {
			const enum fetch_state s = fetch_poll();
			if (s != FETCH_BUSY) {
				busy = false;
				ended(s == FETCH_DONE);
			}
		}
	} else if (settings.server[0] && time_us_64() >= at && !strcmp(timesync_state(), "CONNECTED") && fetch_poll() == FETCH_IDLE) {
		char url[80];
		snprintf(url, sizeof url, "http://%s/weather", settings.server);
		fetch_start(url, (uint8_t *)text, sizeof text - 1);
		turn = fetch_turn();
		busy = true;
	}
	if (!paused && there() && !carded) card();
}

static void draw(struct scope_dl *dl)
{
	if (there()) {
		scope_scene_weather(dl, &weather, t);
		return;
	}
	scope_text(dl, "WEATHER", 0.0f, 0.12f, 0.12f);
	scope_text(dl, !settings.server[0] ? "NO SERVER: @SERVER" : strcmp(timesync_state(), "CONNECTED") ? "NO WI-FI" : error[0] ? error : "LOADING", 0.0f, -0.12f, 0.08f);
}

const struct mode weather_mode = {.enter = enter, .leave = leave, .update = update, .draw = draw};
