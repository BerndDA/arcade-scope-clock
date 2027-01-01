/* SID TUNES and COMICS from the server (@server): remote.c, tunes.c, comics.c and the C64 as they are, the network simulated: slow, failing, tunes of
 * all sizes, and somebody at the buttons. What plays has to be whole and the one chosen; nothing may come into the
 * shared RAM once the scene is left. */
#include <ctype.h>
#define MODE_VAR(part)
#include "../src/system/remote.c"
/* (a second static of the same name) */
#define cur tune_cur
#define file tune_file
#define card tune_card
#include "../src/sound/tunes.c"
#undef cur
#undef file
#undef card
#include "../src/scenes/comics.c"
#define text note_text
#define start note_start
#define change note_change
#define url note_url
#define at note_at
#define asked asked_places
#define got got_places
#define none none_places
#include "../src/system/notes.c"
#undef text
#undef start
#undef change
#undef url
#undef at
#undef asked
#undef got
#undef none

#define CHECK(c, ...) do { if (!(c)) { printf("remote_test: line %d: ", __LINE__); printf(__VA_ARGS__); printf(" (%.2f s)\n", (double)now_us / 1e6); exit(1); } } while (0)

struct settings settings;
static uint64_t now_us = 1000;
static uint32_t seed = 1;
uint64_t time_us_64(void) { return now_us; }
uint32_t get_rand_32(void) { seed ^= seed << 13; seed ^= seed >> 17; return seed ^= seed << 5; }
static uint32_t rnd(uint32_t n) { return get_rand_32() % n; }

/* ---- the rest of the clock */
static const char *wifi = "CONNECTED";
const char *timesync_state(void) { return wifi; }

/* files.h: here only a server */
bool files_any(void) { return settings.server[0]; }
bool files_ready(void) { return settings.server[0] && !strcmp(timesync_state(), "CONNECTED"); }
bool files_pad_new(void) { return false; }
const char *files_name(void) { return settings.server; }
const struct mode *mode_now(void) { return NULL; }
void mode_ram(unsigned parts)
{
	(void)parts;
	memset(list, 0x55, sizeof list);
	memset(own, 0x55, sizeof own);
}
bool sid_bus_queue(uint32_t due, uint8_t reg, uint8_t val) { (void)due; (void)reg; (void)val; return true; }
void sid_bus_flush(void) {}
void sid_bus_fade(void) {}
void sid_bus_model(bool m) { (void)m; }
static int loud = SID_BUS_LOUDEST;
int sid_bus_volume(void) { return loud; }
void sid_bus_set_volume(int v) { loud = v; }
#include "dac_menu.h"
static bool led[DAC_SCENES] = {true, true, true};
bool dac_led_on(enum dac_scene s) { return led[s]; }
void dac_led(enum dac_scene s, bool on) { led[s] = on; }
void viewer_sid(uint32_t due, uint8_t reg, uint8_t val, uint32_t hz) { (void)due; (void)reg; (void)val; (void)hz; }
void viewer_sid_reset(void) {}
void pad_card_begin(void) {}
void pad_card_line(char tag, const char *fmt, ...) { (void)tag; (void)fmt; }
void pad_card_send(void) {}
void pad_picture_later(uint32_t ms) { (void)ms; }
void pad_picture_none(void) {}
static struct scope_sound shown;
void scope_scene_sound(struct scope_dl *dl, const struct scope_sound *s, float dt) { (void)dl; (void)dt; shown = *s; }

/* ---- the server */
#define FILES 40
static uint8_t *files[FILES];
static uint32_t sizes[FILES], crcs[FILES];
static char index_text[4000];
static int FURTHER;              /* lists beside the first, all with the same files */
static unsigned asked[30];       /* how often each list */
static int at_list;
static int trouble;              /* in 100 fetches */

static const uint8_t *src;
static uint8_t *dst;
static uint32_t src_size, src_got;
static uint64_t next_at;
static bool will_fail, will_damage;
static int fetches;
static char stores[3][256];      /* /state/clock on the pad, on the server and on the stick; "": there is none */
static char *stored = stores[1];
static bool stick_here;
static bool comics_stick;        /* stick_sim.h: for COMICS; the notes have their own */
static uint64_t opens;           /* the stick's session, 0: none */
static int sessions;
#define keep_expected sim_expected
#define SIM_NOW now_us
#include "stick_sim.h"
#undef keep_expected
bool sid_bus_up(void) { return !sim_session && (!sim_left || now_us > sim_left + 600000); }
static uint64_t hushed;          /* the clock's own sounds, when; a session's end has them on again */
void sound_pause(void) { hushed = now_us; }
bool keep_expected(void) { return comics_stick ? sim_expected() : stick_here; }
static bool sim_empty;           /* the stick has nothing: the server, if there is one */
enum files_from files_from(void) { return sim_at && !sim_empty ? FROM_STICK : FROM_SERVER; }
bool files_or_stick(void) { return files_any() || keep_expected(); }
uint8_t *mode_ram_list(void) { return own + sizeof own; }
bool keep_open(void) { return stick_here && opens && now_us >= opens; }
static bool pad_here, pad_busy;  /* a pad with a card; it doesn't answer */
static uint32_t epoch;           /* 0: the clock doesn't know the time */
uint32_t clock_seconds(void) { return epoch ? epoch + (uint32_t)(now_us / 1000000) : 0; }
bool files_pad(void) { return pad_here; }
static int state_place(const char *url)
{
	if (!strcmp(url, "http://pad/state/clock")) return 0;
	if (!strcmp(url, "http://keep/state/clock")) { CHECK(keep_open(), "no session"); return 2; }
	CHECK(!strcmp(url, "http://mac:8766/state/clock"), "%s", url);
	return 1;
}
/* What it says behind its number */
static const char *said(const char *t) { return strncmp(t, "notes ", 6) ? t : strchr(t, '\n') + 1; }
static char *put_to;
static uint32_t turns;
static bool putting, missing;     /* missing: there are no notes yet */
uint32_t fetch_turn(void) { return turns; }
void fetch_put(const char *url, const uint8_t *data, uint32_t n)
{
	const int place_ = state_place(url);
	put_to = stores[place_];
	CHECK(n < sizeof stores[0], "%u bytes", n);
	turns++;
	putting = true;
	src = data;
	src_size = n;
	fs = FETCH_BUSY;
	will_fail = (int)rnd(100) < trouble || (!place_ && pad_busy);
	next_at = now_us + 20000 + rnd(200000);
}
void fetch_start(const char *url, uint8_t *to, uint32_t max)
{
	turns++;
	putting = missing = false;
	if (strstr(url, "/state/")) {
		const int from = state_place(url);
		src = (const uint8_t *)stores[from];
		src_size = (uint32_t)strlen(stores[from]);
		CHECK(src_size <= max, "no room for the notes");
		dst = to;
		src_got = 0;
		fs = FETCH_BUSY;
		will_damage = false;
		const bool bad = (int)rnd(100) < trouble || (!from && pad_busy);
		missing = !src_size && !bad;
		will_fail = !src_size || bad;
		next_at = now_us + 20000 + rnd(200000);
		return;
	}
	CHECK(!strncmp(url, "http://stick/", 13) && !strncmp(url + 13, kind, strlen(kind)), "%s", url);
	url += 13 + strlen(kind);
	int which = 0;
	if (islower(url[0]) && islower(url[1])) {
		which = (url[0] - 'a') * 26 + url[1] - 'a' + 1;
		CHECK(which <= FURTHER, "list %d of %d", which, FURTHER);
		url += 2;
	}
	if (!strcmp(url, ".txt")) asked[which]++;
	else CHECK(which == at_list, "a file of list %d, not %d", which, at_list);
	at_list = which;
	CHECK(to >= arena && to + max <= arena + room, "a fetch outside the arena");
	sim_at = keep_ready();
	const bool nobody = !sim_at && !files_ready();
	CHECK(!sim_at || (to + max <= sim_mem && sim_mem + sim_n <= own + sizeof own), "the stick's memory");
	CHECK(!file || to + max <= file || to >= file + list[order[cur]].size, "a fetch over the file in use");
	fetches++;
	src = NULL;
	dst = to;
	src_got = 0;
	if (!strcmp(url, ".txt")) {
		src = (const uint8_t *)index_text;
		src_size = (uint32_t)strlen(index_text);
	} else {
		for (int i = 0; i < FILES; i++)
			if (crcs[i] == strtoul(url + 1, NULL, 16)) { src = files[i]; src_size = sizes[i]; }
	}
	CHECK(src, "no such file: %s", url);
	CHECK(src_size <= max, "no room for it");
	fs = FETCH_BUSY;
	will_fail = (int)rnd(100) < trouble || nobody;
	will_damage = !will_fail && src != (const uint8_t *)index_text && (int)rnd(100) < trouble;
	next_at = now_us + 20000 + rnd(200000);
}
/* As lwIP: at any time, not only when asked */
static void net_time(void)
{
	if (putting) {
		if (fs != FETCH_BUSY || now_us < next_at) return;
		if (!will_fail) snprintf(put_to, sizeof stores[0], "%.*s", (int)src_size, (const char *)src);
		fs = will_fail ? FETCH_FAILED : FETCH_DONE;
		return;
	}
	while (fs == FETCH_BUSY && now_us >= next_at) {
		uint32_t n = 1460 < src_size - src_got ? 1460 : src_size - src_got;
		memcpy(dst + src_got, src + src_got, n);
		src_got += n;
		next_at += 1000 + rnd(6000);
		if (will_fail && (missing || src_got > src_size / 2)) fs = FETCH_FAILED;
		else if (src_got == src_size) {
			if (will_damage) dst[src_size / 2] ^= 1;
			fs = FETCH_DONE;
		}
	}
}
enum fetch_state fetch_poll(void) { return fs; }
void fetch_stop(void) { fs = FETCH_IDLE; turns++; }
uint32_t fetch_got(void) { return src_got; }
uint32_t fetch_size(void) { return src_size; }
const char *fetch_error(void) { return missing ? "the server answered 404" : "the server hung up"; }

/* A tune that only returns, of any length */
static void make(int i, uint32_t size)
{
	uint8_t *f = files[i] = malloc(size);
	for (uint32_t k = 0; k < size; k++) f[k] = (uint8_t)get_rand_32();
	memset(f, 0, 0x7C);
	memcpy(f, "PSID\0\2\0\x7C\x04\0\x04\0\x04\0\0\3\0\1", 18);   /* loads, starts and plays at $0400; 3 songs */
	snprintf((char *)f + 0x16, 32, "TUNE %d", i);
	f[0x7C] = 0x60;   /* RTS */
	sizes[i] = size;
	crcs[i] = crc32(f, size);
}

static void frame(struct scope_input in)
{
	for (int k = 0; k < 20; k++) {
		now_us += 1000;
		net_time();
	}
	if (comics_stick) sim_pass(remote_wants_stick());
	tunes_update(in);
	if (sim_session && playing) CHECK(0, "a tune while the SIDKick is no SID");
	tunes_draw(NULL, 0.02f);
	if (!playing) return;
	CHECK(hushed >= sim_left, "the clock's sounds beside a tune");
	const int t = order[cur];
	char name[33];
	snprintf(name, sizeof name, "TUNE %d", t);
	CHECK(!strcmp(tune.name, name), "%s plays, not %s", tune.name, name);
	CHECK(file_size == sizes[t] && !memcmp(tune_file, files[t], sizes[t]), "%s isn't whole", name);
}

static bool until_plays(int frames)
{
	while (frames-- && !playing) frame((struct scope_input){0});
	return playing;
}

/* ---- COMICS: a comic is a title and pages of one text, which names it */
static int seen;                 /* the comic on the picture, -1: none */
void scope_text(struct scope_dl *dl, const char *s, float x, float y, float h)
{
	(void)dl; (void)x; (void)y; (void)h;
	int n;
	if (sscanf(s, "COMIC %d", &n) == 1) seen = n;
}
float scope_text_width(const char *s, float h) { (void)s; return h; }
void scope_line(struct scope_dl *dl, float a, float b, float c, float d) { (void)dl; (void)a; (void)b; (void)c; (void)d; }
void scope_ellipse(struct scope_dl *dl, float a, float b, float c, float d, uint8_t m) { (void)dl; (void)a; (void)b; (void)c; (void)d; (void)m; }

static void make_comic(int i)
{
	uint8_t *f = files[i] = malloc(100);
	char text[16];
	const uint8_t n = (uint8_t)snprintf(text, sizeof text, "COMIC %d", i);
	uint32_t at = 12;
	memcpy(f, "CMX2\1\0\0\0\x0C\0\0\0", 12);
	f[at++] = (uint8_t)i; f[at++] = 0;
	f[at++] = n; memcpy(f + at, text, n); at += n;
	f[at++] = 1;                  /* a panel: no picture, two pages */
	f[at++] = 0; f[at++] = 0;
	f[at++] = 2;
	for (int p = 0; p < 2; p++) {
		f[at++] = 1; f[at++] = 0;
		f[at++] = 2; memset(f + at, 0, 6); at += 6;
		f[at++] = n; memcpy(f + at, text, n); at += n;
	}
	sizes[i] = at;
	crcs[i] = crc32(f, at);
}

static void comic_frame(struct scope_input in, bool paused)
{
	for (int k = 0; k < 20; k++) {
		now_us += 1000;
		net_time();
	}
	comics_mode.update(paused, in, (struct pad_state){0});
	if (comics_stick) sim_pass(remote_wants_stick());
	seen = -1;
	static struct scope_dl dl;
	comics_mode.draw(&dl);
	if (there) CHECK(seen == cur && seen == place, "comic %d on the picture, %d is chosen", seen, cur);
	else CHECK(seen == -1, "comic %d still there", seen);
}

static void comics_test(void)
{
	int n = snprintf(index_text, sizeof index_text, "SCOPE1 %d\n", FILES);
	for (int i = 0; i < FILES; i++) {
		free(files[i]);
		make_comic(i);
		n += snprintf(index_text + n, sizeof index_text - (size_t)n, "%u %08x %d A comic\n", sizes[i], crcs[i], i);
	}
	const struct scope_input none = {0};
	comics_mode.enter(false);
	for (int k = 0; k < 100 && !there; k++) comic_frame(none, false);
	CHECK(there && place == 0, "no comic");
	for (int k = 0; k < 100; k++) comic_frame(none, false);
	comic_frame((struct scope_input){.right = true}, false);
	CHECK(there && place == 1, "the next isn't there at once");
	comic_frame(none, false);
	comic_frame((struct scope_input){.left = true}, false);
	for (int k = 0; k < 100; k++) comic_frame(none, false);
	CHECK(there && place == 0, "left: %d", place);
	comic_frame((struct scope_input){.left = true}, false);
	for (int k = 0; k < 100; k++) comic_frame(none, false);
	CHECK(there && place == FILES - 1, "left from the first: %d", place);
	/* by itself: the title 4 s, the pages about 4.5 s, then the next, all round */
	int at = place, turns = 0;
	for (int k = 0; k < 50 * 14 * 45; k++) {
		comic_frame(none, false);
		if (place == at) continue;
		CHECK(place == (at + 1) % FILES, "%d after %d", place, at);
		at = place;
		turns++;
	}
	CHECK(turns > FILES, "only %d turns", turns);
	/* where it was, after another scene; behind the menu it stands still */
	comics_mode.leave();
	CHECK(!comic_count() && fs != FETCH_BUSY, "something is left");
	memset(own, 0x55, sizeof own);
	comics_mode.enter(false);
	for (int k = 0; k < 100; k++) comic_frame(none, false);
	CHECK(there && place == at, "back at %d, not %d", place, at);
	for (int k = 0; k < 2000; k++) comic_frame(none, true);
	CHECK(place == at, "it went on behind the menu");

	/* from the stick, no server: all in one session */
	comics_mode.leave();
	strcpy(settings.server, "");
	comics_stick = sim_stick = true;
	comics_mode.enter(false);
	for (int k = 0; k < 2000 && !there; k++) comic_frame(none, false);
	CHECK(there && place == at && nkept == KEPT, "%d from the stick", nkept);
	for (int k = 0; k < KEPT - 1; k++) { comic_frame((struct scope_input){.right = true}, false); CHECK(there, "not at once"); comic_frame(none, false); }
	CHECK(sim_sessions == 1, "%d sessions", sim_sessions);
	comic_frame((struct scope_input){.right = true}, false);        /* (one more than it notes) */
	CHECK(!there, "from where?");
	for (int k = 0; k < 2000 && !there; k++) comic_frame(none, false);
	CHECK(there && sim_sessions == 2, "the next ones");
	strcpy(settings.server, "mac:8766");

	trouble = 10;
	for (int i = 0; i < 300000; i++) {
		const uint32_t r = rnd(60);
		if (!rnd(3000)) sim_pulled = !sim_pulled;
		if (!rnd(3000)) keep_leave();
		if (!rnd(50000)) { comics_mode.leave(); keep_leave(); comics_stick = !comics_stick; comics_mode.enter(false); }
		if (!rnd(2000)) wifi = strcmp(wifi, "CONNECTED") ? "CONNECTED" : "RETRY";
		if (!rnd(1500)) {
			comics_mode.leave();
			CHECK(!comic_count() && fs != FETCH_BUSY, "something is left");
			memset(own, 0x55, sizeof own);
			comics_mode.enter(false);
		}
		comic_frame((struct scope_input){.left = r == 0, .right = r == 1 || r == 2, .fire = r == 3}, !rnd(4));
	}
	trouble = 0;
	wifi = "CONNECTED";
	for (int k = 0; k < 1000 && !there; k++) comic_frame(none, false);
	CHECK(there, "it doesn't come back");
	comics_mode.leave();
	comics_stick = false;
}

/* SID TUNES from the stick: several in a session, further lists, no server; then a bad one, pulled out and in again */
static void tunes_stick_test(void)
{
	char list_[sizeof index_text];
	snprintf(list_, sizeof list_, "SCOPE1 %d%s", FILES + 1, strchr(index_text, '\n'));
	strcpy(index_text, list_);
	char *const was = strdup(index_text);
	const struct scope_input none = {0}, right = {.right = true}, left = {.left = true};

	for (int lists_ = 0; lists_ < 2; lists_++) {
		FURTHER = lists_ ? 5 : 0;
		if (lists_) {
			char *const rest = strdup(strchr(was, '\n'));
			snprintf(index_text, sizeof index_text, "SCOPE1 %d %d%s", FILES + 1, FURTHER, rest);
			free(rest);
		}
		strcpy(settings.server, "");
		wifi = "OFF";
		trouble = 0;
		comics_stick = sim_stick = true;
		sim_pulled = sim_gone = false;
		tunes_enter();
		CHECK(until_plays(1000), "nothing from the stick");
		sim_sessions = 1;
		const int n = 10 * FILES;
		for (int i = 0; i < n; i++) {
			frame(none);
			const bool near = nkept > 1 && here((cur + 1) % count) && !(lists && cur == count - 1);
			frame(right);
			CHECK(playing == near, "the next tune: %d, here %d", playing, near);
			CHECK(until_plays(1000), "the next doesn't come");
		}
		CHECK(sim_sessions < n / 2, "%d sessions for %d tunes", sim_sessions, n);
		printf("remote_test: %d tunes from the stick in %d sessions\n", n, sim_sessions);
		for (int i = 0; i < 2 * FILES; i++) { frame(none); frame(left); CHECK(until_plays(1000), "the one before doesn't come"); }
		tunes_menu.change(0, 1);
		frame(none);
		CHECK(!playing, "the old tune plays on");
		CHECK(until_plays(1000), "no classics from the stick");
		tunes_menu.change(0, 1);
		tunes_leave();
		keep_leave();

		strcpy(settings.server, "mac:8766");
		wifi = "CONNECTED";
		trouble = 10;
		for (int i = 0; i < 200000; i++) {
			const uint32_t r = rnd(60);
			if (!rnd(3000)) sim_pulled = !sim_pulled;
			if (!rnd(3000)) keep_leave();
			if (!rnd(2000)) wifi = strcmp(wifi, "CONNECTED") ? "CONNECTED" : "RETRY";
			if (!rnd(3000)) tunes_menu.change(0, 1);
			if (!rnd(1500)) {
				tunes_leave();
				CHECK(fs != FETCH_BUSY, "it writes on after the scene");
				keep_leave();
				tunes_enter();
			}
			frame((struct scope_input){.left = r == 0, .right = r == 1 || r == 2, .fire = r == 3});
		}
		trouble = 0;
		wifi = "CONNECTED";
		CHECK(until_plays(2000), "it doesn't come back");
		if (tunes_classics()) tunes_choose(false);
		tunes_leave();
		keep_leave();
	}
	/* a stick without tunes beside a server: one session, and then the next is there in time */
	FURTHER = 0;
	strcpy(index_text, was);
	sim_pulled = sim_gone = false;
	sim_empty = true;
	sim_sessions = 0;
	tunes_enter();
	CHECK(until_plays(1000), "nothing from the server beside the stick");
	for (int i = 0; i < 2 * FILES; i++) {
		for (int k = 0; k < 100; k++) frame(none);
		const bool fits = file_size + sizes[order[(cur + 1) % ntunes]] <= REMOTE_ROOM;
		frame(right);
		CHECK(playing == fits, "the next tune from the server");
		CHECK(until_plays(100), "the next doesn't come");
	}
	CHECK(sim_sessions == 1, "%d sessions for nothing", sim_sessions);
	tunes_leave();
	sim_empty = false;
	comics_stick = sim_stick = sim_pulled = sim_gone = false;
	FURTHER = 0;
	sim_left = 0;
	sim_sessions = 0;
	strcpy(index_text, was);
	free(was);
}

/* ---- the notes, beside COMICS, which needs the fetcher itself */
static char radio_name[40] = "80s80s Depeche Mode";
static bool in_order;
bool snes_tunes_in_order(void) { return in_order; }
void snes_tunes_order(bool o) { in_order = o; }
const char *radio_station(void) { return radio_name; }
void radio_want(int n, const char *name) { settings.station = (uint8_t)n; snprintf(radio_name, sizeof radio_name, "%s", name); }
const char *const scene_names[SCENE_COUNT] = {[0 ... SCENE_COUNT - 1] = "?", [SCENE_TEST] = "TEST", [SCENE_DIGITAL] = "DIGITAL", [SCENE_ANALOG] = "ANALOG", [SCENE_COMICS] = "COMICS", [SCENE_RADIO] = "RADIO"};
static enum scene on;
enum scene app_scene(void) { return on; }
void app_set_scene(enum scene s, bool attract)
{
	(void)attract;
	if (on == SCENE_COMICS) comics_mode.leave();
	on = s;
	if (on == SCENE_COMICS) comics_mode.enter(true);
	notes_scene(s);
}
static bool chimes = true;
bool sound_chimes(void) { return chimes; }
static bool crazy_on;
bool crazy_sounds_on(void) { return crazy_on; }
void crazy_sounds(bool on) { crazy_on = on; }
void sound_set_chimes(bool c) { chimes = c; }
static void clock_starts(void)
{
	loud = SID_BUS_LOUDEST;
	settings.h12 = crazy_on = false;
	chimes = led[0] = led[1] = led[2] = true;
	if (on == SCENE_COMICS) comics_mode.leave();
	fetch_stop();
	note_start = WAITS;
	running = sending = changed = heard = own_scene = own_station = false;
	own_options = 0;
	owed = asked_places = got_places = none_places = 0;
	number = 0;
	classics = false;
	in_order = false;
	noted = SCENE_DIGITAL;
	note_at = 0;
	tries = 0;
	on = SCENE_DIGITAL;
	settings.station = 0;
	notes_start();
}
static void notes_run(float seconds)
{
	for (int i = 0; i < (int)(seconds * 50.0f); i++) {
		if (on == SCENE_COMICS) comic_frame((struct scope_input){.right = !rnd(100)}, false);
		else for (int k = 0; k < 20; k++) { now_us += 1000; net_time(); }
		if (!stick_here || !notes_want_stick() || (on != SCENE_DIGITAL && on != SCENE_ANALOG)) opens = 0;
		else if (!opens) { opens = now_us + 2500000; sessions++; }
		notes_poll();
	}
}
static void notes_test(void)
{
	stored[0] = 0;
	clock_starts();
	notes_run(20);
	CHECK(on == SCENE_DIGITAL && !stored[0], "without notes: %d", on);
	settings.station = 4;
	notes_station();
	app_set_scene(SCENE_ANALOG, true);
	notes_run(1);
	app_set_scene(SCENE_COMICS, true);
	notes_run(10);
	CHECK(!strcmp(said(stored), "scene COMICS\nstation 4 80s80s Depeche Mode\nhours 24\n"), "stored: %s", stored);
	radio_name[0] = 0;
	clock_starts();
	notes_run(3);
	CHECK(on == SCENE_COMICS && settings.station == 4 && !strcmp(radio_name, "80s80s Depeche Mode"), "not back: %d, %d, %s", on, settings.station, radio_name);
	clock_starts();
	app_set_scene(SCENE_ANALOG, true);      /* somebody is quicker than the network */
	notes_run(10);
	CHECK(on == SCENE_ANALOG && !strncmp(said(stored), "scene ANALOG", 12), "%d, %s", on, stored);
	/* SNES TUNES' order: stored, back after a start, and not lost if something else is chosen before the notes are here */
	strcpy(stored, "scene ANALOG\nstation 4 80s80s Depeche Mode\n");
	clock_starts();
	notes_run(5);
	CHECK(!in_order, "in order from nowhere");
	classics = true;
	notes_option(NOTE_TUNES);
	notes_run(10);
	CHECK(strstr(stored, "tunes classics\n"), "stored: %s", stored);
	clock_starts();
	in_order = true;
	notes_option(NOTE_SNES);
	notes_run(12);
	CHECK(classics && in_order && strstr(stored, "snes in order\ntunes classics\n"), "one choice lost by the other: %s", stored);
	classics = false;
	notes_option(NOTE_TUNES);
	notes_run(10);
	CHECK(!strcmp(said(stored), "scene ANALOG\nstation 4 80s80s Depeche Mode\nhours 24\nsnes in order\n"), "stored: %s", stored);
	clock_starts();
	app_set_scene(SCENE_COMICS, true);
	notes_run(12);
	CHECK(in_order && on == SCENE_COMICS && settings.station == 4 && !strcmp(said(stored), "scene COMICS\nstation 4 80s80s Depeche Mode\nhours 24\nsnes in order\n"), "%d, stored: %s", in_order, stored);
	/* the clock's menu: 12 hours and no chimes, back after a start; what is chosen before the notes are here stays */
	settings.h12 = crazy_on = true; chimes = led[DAC_RADIO] = false;
	notes_option(NOTE_RADIO_LED); notes_option(NOTE_CRAZY); notes_option(NOTE_HOURS); notes_option(NOTE_CHIMES);
	notes_run(10);
	CHECK(strstr(stored, "\nhours 12\nno chimes\ncrazy sounds\nsnes in order\nradio led off\n"), "stored: %s", stored);
	clock_starts();
	notes_run(12);
	CHECK(settings.h12 && !chimes && crazy_on && !led[DAC_RADIO] && led[DAC_MOD], "12 hours %d, chimes %d", settings.h12, chimes);
	clock_starts();
	settings.h12 = crazy_on = false; chimes = led[DAC_RADIO] = true; led[DAC_MOD] = led[DAC_GAMEBOY] = false;
	notes_option(NOTE_RADIO_LED); notes_option(NOTE_MOD_LED); notes_option(NOTE_GAMEBOY_LED); notes_option(NOTE_CRAZY); notes_option(NOTE_HOURS); notes_option(NOTE_CHIMES);
	notes_run(12);
	CHECK(!settings.h12 && chimes && strstr(stored, "hours 24\nsnes in order\nmod led off\ngame boy led off\n"), "stored: %s", stored);
	clock_starts();
	notes_run(12);
	CHECK(led[DAC_RADIO] && !led[DAC_MOD] && !led[DAC_GAMEBOY], "the LEDs after a start: %d, %d", led[DAC_RADIO], led[DAC_MOD]);
	led[DAC_MOD] = led[DAC_GAMEBOY] = true;
	notes_option(NOTE_MOD_LED); notes_option(NOTE_GAMEBOY_LED);
	notes_run(10);
	clock_starts();
	notes_option(NOTE_SNES);                         /* chosen: RANDOM */
	notes_run(12);
	CHECK(!in_order && on == SCENE_COMICS && !strcmp(said(stored), "scene COMICS\nstation 4 80s80s Depeche Mode\nhours 24\n"), "stored: %s", stored);
	app_set_scene(SCENE_ANALOG, true);
	notes_run(10);
	/* the volume: back after a start, unless it was turned before the notes are here; the loudest isn't noted */
	sid_bus_set_volume(6);
	notes_option(NOTE_VOLUME);
	notes_run(10);
	CHECK(strstr(stored, "\nvolume 6\n"), "stored: %s", stored);
	clock_starts();
	notes_run(12);
	CHECK(loud == 6, "the volume after a start: %d", loud);
	clock_starts();
	sid_bus_set_volume(SID_BUS_LOUDEST);
	notes_option(NOTE_VOLUME);
	notes_run(12);
	CHECK(loud == SID_BUS_LOUDEST && !strstr(stored, "volume"), "turned before they came: %d, %s", loud, stored);
	/* a server that doesn't answer at first: nothing is written over what it knows */
	strcpy(stored, "scene ANALOG\nstation 4 80s80s Depeche Mode\nsnes in order\n");
	trouble = 100;
	clock_starts();
	app_set_scene(SCENE_COMICS, true);
	notes_run(40);
	trouble = 0;
	app_set_scene(SCENE_DIGITAL, true);
	notes_run(12);
	CHECK(strstr(stored, "snes in order") && strstr(stored, "station 4"), "stored: %s", stored);
	strcpy(stored, "scene RADIO\n");
	clock_starts();
	on = SCENE_VIDEO;                       /* (never noted) */
	notes_run(10);
	CHECK(on == SCENE_VIDEO, "a video interrupted");
	strcpy(stored, "scene NOSUCH\nstation 999\nrubbish");
	clock_starts();
	notes_run(10);
	CHECK(on == SCENE_DIGITAL && !settings.station, "rubbish believed");
	/* changes at any moment, also while one is sent: the last one counts */
	for (int i = 0; i < 300; i++) {
		static const enum scene some[] = {SCENE_DIGITAL, SCENE_ANALOG, SCENE_COMICS, SCENE_RADIO};
		for (int k = 0; k < 3; k++) {
			app_set_scene(some[rnd(4)], true);
			notes_run((float)rnd(3600) / 1000.0f);
		}
		notes_run(12);
		char want[40];
		snprintf(want, sizeof want, "scene %s\n", scene_names[on]);
		CHECK(!strncmp(said(stored), want, strlen(want)), "round %d: %s instead of %s", i, stored, want);
	}
	/* the pad's card, too: both get every change; one that was away then has older notes, and the newer count after a start */
	for (int known = 0; known < 2; known++) {
		epoch = known ? 1798444800u : 0;
		pad_here = true;
		stores[0][0] = 0;
		strcpy(stored, "scene COMICS\nstation 4 80s80s\n");        /* an older clock's, without a number */
		clock_starts();
		notes_run(12);
		CHECK(on == SCENE_COMICS && settings.station == 4, "the server's not taken: %d, %d, start %d heard %d got %u none %u asked %u text %s", on, settings.station, (int)note_start, heard, got_places, none_places, asked_places, stored);
		app_set_scene(SCENE_ANALOG, true);
		notes_run(10);
		CHECK(!strcmp(stores[0], stores[1]) && strstr(stored, "scene ANALOG"), "not both: %s, %s", stores[0], stores[1]);
		pad_busy = true;
		app_set_scene(SCENE_COMICS, true);
		notes_run(40);
		CHECK(strstr(stores[0], "ANALOG") && strstr(stores[1], "COMICS"), "%s, %s", stores[0], stores[1]);
		pad_busy = false;
		clock_starts();
		notes_run(12);
		CHECK(on == SCENE_COMICS, "the pad's older notes count");
		app_set_scene(SCENE_DIGITAL, true);
		notes_run(10);
		CHECK(!strcmp(stores[0], stores[1]), "not both again: %s, %s", stores[0], stores[1]);
		/* the server away: the pad's are the newer */
		pad_here = false;                    /* it comes later */
		app_set_scene(SCENE_ANALOG, true);
		notes_run(10);
		CHECK(strstr(stores[0], "DIGITAL") && strstr(stores[1], "ANALOG"), "%s, %s", stores[0], stores[1]);
		pad_here = true;
		notes_run(10);
		CHECK(!strcmp(stores[0], stores[1]), "the pad came and got nothing: %s, %s", stores[0], stores[1]);
		/* nobody knows, but one of them doesn't answer: nothing is stored over it */
		stores[0][0] = 0;
		strcpy(stored, "notes 5\nscene ANALOG\nsnes in order\n");
		pad_busy = true;
		clock_starts();
		notes_run(12);
		CHECK(on == SCENE_ANALOG && in_order, "the server's alone");
		pad_busy = pad_here = false;
	}
	/* the stick: alone, without any Wi-Fi; then the server's newer ones count; stored seldom, only from the clock's face */
	epoch = 0;
	stick_here = true;
	wifi = "RETRY";
	memset(stores, 0, sizeof stores);
	clock_starts();
	notes_run(60);
	CHECK(!stores[2][0] && heard, "stored without news: %s", stores[2]);
	sid_bus_set_volume(5);
	notes_option(NOTE_VOLUME);
	app_set_scene(SCENE_ANALOG, true);
	notes_run(15);
	CHECK(!stores[2][0], "too soon");
	sessions = 0;
	notes_run(15);
	CHECK(strstr(stores[2], "scene ANALOG") && strstr(stores[2], "volume 5") && sessions == 1, "not on the stick, %d sessions: %s", sessions, stores[2]);
	clock_starts();
	notes_run(40);
	CHECK(on == SCENE_ANALOG && loud == 5, "not from the stick: %d, %d", on, loud);
	app_set_scene(SCENE_COMICS, true);
	notes_run(60);
	CHECK(strstr(stores[2], "ANALOG"), "stored while it may sound");
	app_set_scene(SCENE_DIGITAL, true);
	notes_run(60);
	CHECK(strstr(stores[2], "DIGITAL") && !stored[0], "%s, %s", stores[2], stored);
	wifi = "CONNECTED";
	notes_run(10);
	CHECK(!strcmp(stores[1], stores[2]), "not on the server when it came: %s", stored);
	app_set_scene(SCENE_COMICS, true);
	notes_run(10);
	CHECK(strstr(stored, "COMICS") && strstr(stores[2], "DIGITAL"), "%s, %s", stored, stores[2]);
	clock_starts();
	notes_run(20);
	CHECK(on == SCENE_COMICS && loud == 5, "the stick's older notes count: %d", on);
	stick_here = false;
	epoch = 1798444800u;
	trouble = 100;                          /* a dead server: no end of trying */
	app_set_scene(on == SCENE_ANALOG ? SCENE_DIGITAL : SCENE_ANALOG, true);
	notes_run(60);
	const uint32_t was = turns;
	notes_run(60);
	CHECK(turns == was, "it never gives up");
	trouble = 0;
	app_set_scene(SCENE_DIGITAL, true);
}

int main(void)
{
	int n = snprintf(index_text, sizeof index_text, "SCOPE1 %d\n", FILES + 1);
	n += snprintf(index_text + n, sizeof index_text - (size_t)n, "99999 12345678 too large.sid\n");
	for (int i = 0; i < FILES; i++) {
		make(i, i == 0 ? 0xFC7D : i == 1 ? 0xFC00 : i % 4 == 0 ? 20000 + rnd(30000) : 500 + rnd(9000));
		n += snprintf(index_text + n, sizeof index_text - (size_t)n, "%u %08x Tune %d.sid\n", sizes[i], crcs[i], i);
	}
	strcpy(settings.server, "mac:8766");

	/* without trouble: the next one is there, so it plays in the frame of the press, unless the two are too large together */
	tunes_enter();
	CHECK(until_plays(100), "nothing plays");
	CHECK(ntunes == FILES, "%d tunes", ntunes);
	int waited = 0;
	for (int i = 0; i < 2 * FILES; i++) {
		for (int k = 0; k < 100; k++) frame((struct scope_input){0});
		const bool fits = file_size + sizes[order[(cur + 1) % ntunes]] <= REMOTE_ROOM;
		frame((struct scope_input){.right = true});
		CHECK(playing == fits, "the next tune %s", fits ? "isn't there" : "is there already?");
		waited += !fits;
		CHECK(until_plays(100), "the next doesn't come");
		frame((struct scope_input){0});
		frame((struct scope_input){.fire = true});
		CHECK(playing && cur_song == 2, "the next song: %d", cur_song);
	}

	/* random presses, a bad network, the scene left at any moment */
	trouble = 10;
	int played = 0, lost = 0;
	for (int i = 0; i < 150000; i++) {
		struct scope_input in = {0};
		const uint32_t r = rnd(60);
		if (r == 0) in.left = true;
		else if (r <= 2) in.right = true;
		else if (r == 3) in.fire = true;
		if (!rnd(2000)) wifi = strcmp(wifi, "CONNECTED") ? "CONNECTED" : "RETRY";
		if (!rnd(1500)) {
			tunes_leave();
			CHECK(fs != FETCH_BUSY, "it writes on after the scene");
			tunes_enter();
		}
		frame(in);
		played += playing;
		lost += remote_state() == REMOTE_FAILED;
	}
	trouble = 0;
	wifi = "CONNECTED";
	CHECK(until_plays(1000), "it doesn't come back");

	/* further lists: each comes, one played through goes on to another, also in a bad network */
	tunes_leave();
	FURTHER = 28;
	char *const rest = strdup(strchr(index_text, '\n'));
	n = snprintf(index_text, sizeof index_text, "SCOPE1 %d %d%s", FILES + 1, FURTHER, rest);
	CHECK(n < (int)sizeof index_text, "too long");
	memset(asked, 0, sizeof asked);
	tunes_enter();
	CHECK(until_plays(200), "nothing plays from the further lists");
	for (int i = 0; i < 400; i++) {
		unsigned before = 0, after = 0;
		for (int k = 0; k <= FURTHER; k++) before += asked[k];
		CHECK(cur == i % FILES, "place %d after %d", cur, i);
		frame((struct scope_input){.right = true});
		CHECK(until_plays(200), "the next doesn't come");
		frame((struct scope_input){0});
		for (int k = 0; k <= FURTHER; k++) after += asked[k];
		CHECK(after - before == (i % FILES == FILES - 1), "%u lists for a tune", after - before);
	}
	trouble = 5;
	for (int i = 0; i < 100000; i++) {
		if (!rnd(300)) {
			tunes_leave();
			CHECK(fs != FETCH_BUSY, "it writes on after the scene");
			tunes_enter();
		}
		frame((struct scope_input){.right = i % 7 == 0, .left = i % 50 == 1});
	}
	trouble = 0;
	for (int k = 0; k <= FURTHER; k++) CHECK(asked[k], "list %d never", k);
	/* CLASSICS in its menu: at once, and only the first list; ALL again: the others, too */
	CHECK(until_plays(1000), "it doesn't come back");
	memset(asked, 0, sizeof asked);
	tunes_menu.change(0, 1);
	frame((struct scope_input){0});
	CHECK(!playing && !strcmp(tunes_menu.value(0), "CLASSICS"), "the old tune plays on");
	for (int i = 0; i < 100; i++) {
		CHECK(until_plays(300), "no classics");
		frame((struct scope_input){.right = true});
		frame((struct scope_input){0});
	}
	for (int k = 1; k <= FURTHER; k++) CHECK(!asked[k], "list %d with CLASSICS", k);
	tunes_menu.change(0, 1);
	for (int i = 0; i < 400; i++) {
		CHECK(until_plays(300), "not all again");
		frame((struct scope_input){.right = true});
		frame((struct scope_input){0});
	}
	unsigned others = 0;
	for (int k = 1; k <= FURTHER; k++) others += asked[k];
	CHECK(others, "still only the classics");
	CHECK(until_plays(1000), "it doesn't come back");
	FURTHER = 0;
	free(rest);

	tunes_leave();
	tunes_stick_test();

	/* no Wi-Fi, and lists that are none */
	wifi = "OFF";
	tunes_enter();
	frame((struct scope_input){0});
	CHECK(!shown.on && !strcmp(shown.hint, "NO WI-FI: @WIFI"), "%s", shown.hint);
	wifi = "CONNECTED";
	static const char *const odd[] = {"", "<html>\n", "SCOPE1 1\nx\n", "SCOPE1 1\n500 12 short\n", "SCOPE1 0\n", "SCOPE1 1\n500"};
	for (unsigned i = 0; i < sizeof odd / sizeof *odd; i++) {
		tunes_leave();
		strcpy(index_text, odd[i]);
		tunes_enter();
		for (int k = 0; k < 40; k++) frame((struct scope_input){.right = k & 1});
		CHECK(remote_state() == REMOTE_FAILED && !playing, "list %u: %d", i, remote_state());
	}
	tunes_leave();
	comics_test();
	notes_test();
	settings.server[0] = 0;
	tunes_enter();
	frame((struct scope_input){.right = true});
	CHECK(!shown.on && !strcmp(shown.hint, "NO SERVER: @SERVER"), "%s", shown.hint);
	printf("remote_test: ok (%d fetches; %d of %d next tunes too large to wait beside; with a bad network it played %d %%, waited for a new try %d %%)\n",
	       fetches, waited, 2 * FILES, played / 1500, lost / 1500);
	return 0;
}
