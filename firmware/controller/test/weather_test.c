/* WEATHER from the server to the picture, on a simulated fetch; stills for the README: build-host/weather*.svg */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fetch.h"
#include "pad.h"
#include "settings.h"
#include "svg.h"
#include "timesync.h"
#include "weather_scene.h"

struct settings settings;
static uint64_t now = 1000000;
uint64_t time_us_64(void) { return now; }
static const char *wifi = "CONNECTING";
const char *timesync_state(void) { return wifi; }

/* the server */
static enum fetch_state state = FETCH_IDLE;
static uint32_t turns, size;
static uint8_t *to;
static int starts, stops, pictures;
static char url[96];
static const char *why = "";
void fetch_start(const char *u, uint8_t *t, uint32_t max) { (void)max; snprintf(url, sizeof url, "%s", u); to = t; state = FETCH_BUSY; turns++; starts++; }
uint32_t fetch_turn(void) { return turns; }
enum fetch_state fetch_poll(void) { return state; }
void fetch_stop(void) { state = FETCH_IDLE; stops++; }
uint32_t fetch_size(void) { return size; }
const char *fetch_error(void) { return why; }
static void answers(const char *s) { size = (uint32_t)strlen(s); memcpy(to, s, size); state = FETCH_DONE; }
static void fails(const char *s) { why = s; state = FETCH_FAILED; }

void pad_card_begin(void) {}
void pad_card_line(char tag, const char *fmt, ...) { (void)tag; (void)fmt; }
void pad_card_send(void) {}
void pad_picture_later(uint32_t ms) { (void)ms; pictures++; }
void pad_picture_none(void) {}

static struct scope_dl dl;
static int bad;
#define CHECK(x) do { if (!(x)) { printf("weather_test: line %d: %s\n", __LINE__, #x); bad++; } } while (0)
static void run(float s)
{
	for (int i = 0; i < (int)(s * 50.0f); i++) {
		weather_mode.update(false, (struct scope_input){0}, (struct pad_state){0});
		now += 20000;
	}
}
static int shapes(void) { scope_dl_begin(&dl, 0, 0); scope_dl_round(&dl, SCOPE_TUBE_R); weather_mode.draw(&dl); return dl.n; }

#define GOOD "WEATHER1\nnow -12 2 0\nday 6 80 6 1\nday 0 71 -2 -11\nday 1 95 18 9\n"

int main(void)
{
	struct scope_weather w = {0};
	CHECK(weather_read(GOOD, &w));
	CHECK(w.temp == -12 && w.code == 2 && !w.night && w.day[0].wday == 6 && w.day[1].low == -11 && w.day[2].code == 95 && w.day[2].high == 18);
	for (size_t n = 0; n < sizeof GOOD - 3; n++) {       /* cut off anywhere: no, and w stays */
		char s[sizeof GOOD];
		snprintf(s, n + 1, "%s", GOOD);
		CHECK(!weather_read(s, &w) && w.temp == -12);
	}
	CHECK(!weather_read("<html>", &w) && !weather_read("WEATHER1\nnow 1 2 0\nday 7 1 1 1\nday 0 1 1 1\nday 1 1 1 1\n", &w));

	/* nothing without a server and the Wi-Fi */
	weather_mode.enter(false);
	run(1);
	strcpy(settings.server, "mac:8766");
	run(1);
	CHECK(!starts && shapes() > 5);
	wifi = "CONNECTED";
	state = FETCH_BUSY;                     /* another's */
	run(1);
	CHECK(!starts);
	state = FETCH_IDLE;
	run(0.1f);
	CHECK(starts == 1 && !strcmp(url, "http://mac:8766/weather"));
	turns++;                                /* the notes took it */
	state = FETCH_IDLE;
	run(0.1f);
	CHECK(starts == 2 && !stops);
	fails("the server answered 404");
	run(5);
	CHECK(starts == 2 && stops == 1 && !pictures);
	run(6);
	CHECK(starts == 3);
	answers("rubbish");
	run(11);
	CHECK(starts == 4 && !pictures);
	answers(GOOD);
	run(60);
	CHECK(starts == 4 && pictures == 1);
	CHECK(shapes() > 50);
	/* left and back: still there, not asked again */
	weather_mode.leave();
	weather_mode.enter(false);
	run(60);
	CHECK(starts == 4 && shapes() > 50 && pictures == 2);
	run(15 * 60);
	CHECK(starts == 5);
	weather_mode.leave();                   /* in the middle of one */
	CHECK(state == FETCH_IDLE);
	weather_mode.enter(false);
	run(0.1f);
	for (int i = 0; i < 1000; i++) {        /* the server is off: the last one for 3 hours */
		fails("no answer");
		run(11);
		if (i == 600) CHECK(shapes() > 50);
	}
	const int n = shapes();
	CHECK(n < 50);

	/* every sky: in the screen and short enough not to flicker */
	static const int codes[] = {0, 2, 3, 45, 51, 61, 80, 71, 95, 1234, -1};
	int most = 0;
	for (int k = 0; k < 11 * 500; k++) {
		for (int i = 0; i < 3; i++) w.day[i].code = codes[(k + i) % 11];
		w.code = codes[k % 11];
		w.night = k & 1;
		scope_dl_begin(&dl, 0, 0);
		scope_scene_weather(&dl, &w, (float)k * 0.02f);
		CHECK(!dl.dropped);
		for (int i = 0; i < dl.n; i++) {
			float x, y, rx, ry;
			scope_orbit_shape(&dl, &dl.items[i], &x, &y, &rx, &ry);
			CHECK(fabsf(x) + rx < 1.2f && fabsf(y) + ry < 1.0f);
		}
		const int o = scope_dl_orbits(&dl);
		if (o > most) most = o;
	}
	CHECK(most < SCOPE_THIN_MAX_ORBITS);

	/* stills */
	weather_read(GOOD, &w);
	scope_dl_begin(&dl, 0, 0);
	scope_scene_weather(&dl, &w, 3.3f);
	svg_list("build-host/weather.svg", &dl, 700);
	scope_dl_begin(&dl, 0, 0);
	for (int i = 0; i < SCOPE_SKY_COUNT + 2; i++)
		scope_weather_icon(&dl, (enum scope_sky)(i % SCOPE_SKY_COUNT), i >= SCOPE_SKY_COUNT, -0.76f + 0.38f * (float)(i % 5), 0.5f - 0.5f * (float)(i / 5), 0.16f, 3.3f);
	svg_list("build-host/weather-icons.svg", &dl, 900);
	if (!bad) printf("weather_test: ok, at most %d orbits\n", most);
	return bad != 0;
}
