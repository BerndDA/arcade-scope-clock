/*
 * SID TUNES, see tunes.h. With the whole 64 KB of C64 RAM (no C64_PAGED: the
 * Pico has room).
 *
 * The main loop runs the emulator 25 ms ahead of time (a frame and a bit),
 * and every write goes to the SID board's bus with its due time: the
 * period's start plus its cycle stamp. A hardware alarm sends each at its
 * moment (sid_bus.c), so the writes come spread as on a C64, not in a burst
 * at frame time. The picture runs those 25 ms ahead of the sound.
 *
 * The tunes are in the flash, or with a server in the settings (@server) there: then its index is fetched when the
 * scene starts, and the tunes one by one into arena[]. While one plays the next in the order is fetched, too, so it
 * is there when it is chosen: one lies at the arena's start, the other at its end. A lost server: everything from the
 * index on again, every few seconds.
 */
#include "tunes.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "c64.h"
#include "fetch.h"
#include "pad.h"
#include "pico/rand.h"
#include "pico/stdlib.h"
#include "settings.h"
#include "mode.h"
#include "sid_bus.h"
#include "sid_env.h"
#include "store.h"
#include "timesync.h"
#include "viewer.h"

#define MAX_VOL      512   /* volume writes per period kept for the digi picture */
#define MAX_PER_CALL 16    /* play calls in one frame at most (a 16x multi-speed tune at 50 Hz frames) */
#define LEAD_US      25000 /* the emulator runs this far ahead of the sound */

#define LIST_MAX     1024  /* tunes of the server's */
#define ARENA        0x12000   /* the largest .sid file is 64 KB and its header */
#define RETRY_US     5000000

/* The files "tunes/..." (store.h), read in place, or the server's */
static int ntunes;
static const uint8_t *file;      /* the current tune's */
static uint32_t file_size;

/* The server's */
static enum { NO_SERVER, WIFI, INDEX, TUNE, READY, RETRY } net;   /* READY: the current one is here (it may not play) */
static struct { uint32_t size, crc; } list[LIST_MAX] MODE_VAR(tunes);
static uint8_t arena[ARENA] MODE_VAR(tunes);
static int getting, ahead;       /* places in order[]: on its way, here before its time; -1: none */
static uint8_t *getting_at, *ahead_at;
static bool tried;               /* the next one: asked for, it isn't again until another tune is chosen */
static uint64_t retry_at;

static int cur, cur_song = 1;   /* cur: the place in order[] */
static uint16_t order[LIST_MAX] MODE_VAR(tunes);   /* the tunes in a shuffled order, new each time the scene starts */
static bool playing;
static struct sid_tune tune;
static char err[48];             /* shown instead of the author when it won't play */
static uint32_t clock_hz, period_us;
static uint64_t next_us;         /* when the next period starts (sound time) */
static uint64_t period_start;    /* when the one being emulated starts: its writes' time 0 */
static uint64_t busy_us;         /* in the emulator, for tunes_load() */

/* What the scene draws: the registers, the envelopes, a digi's samples */
static struct sid_env env;       /* the envelope model, fed with every write */
static uint32_t env_at;          /* its time in this period (cycles) */
static struct { uint16_t cycle; uint8_t v; } vols[MAX_VOL] MODE_VAR(tunes);
static int nvol, vol_start;      /* writes to $D418 in this period; the volume before it */
static uint8_t digi[256] MODE_VAR(tunes);
static int digi_n;

/* A SID write: to the bus at its time, and to the picture's models */
void sid_out(uint8_t reg, uint8_t val, uint32_t cycle)
{
	const struct mode *m = mode_now();

	if (m && m->sid && m->sid(reg, val, cycle)) return;
	uint32_t due = (uint32_t)(period_start + (uint64_t)cycle * 1000000u / clock_hz);
	sid_bus_queue(due, reg, val);
	viewer_sid(due, reg, val, clock_hz);
	if (cycle > env_at) {
		sid_env_run(&env, cycle - env_at);
		env_at = cycle;
	}
	sid_env_write(&env, reg, val);
	if (reg == 0x18 && nvol < MAX_VOL && cycle < 65536) {
		vols[nvol].cycle = (uint16_t)cycle;
		vols[nvol++].v = val & 15;
	}
}

/* After a period: a digi's volume nibble as 256 samples at 22.05 kHz before
 * the period's end (as the simulator does) */
static void digi_snapshot(uint32_t period)
{
	digi_n = 0;
	if (nvol > 20) {
		uint32_t step = clock_hz / 22050, from = period > 256 * step ? period - 256 * step : 0;
		int k = 0, v = vol_start;
		bool moves = false;
		for (int i = 0; i < 256; i++) {
			uint32_t c = from + (uint32_t)i * step;
			while (k < nvol && vols[k].cycle <= c) v = vols[k++].v;
			digi[i] = (uint8_t)v;
			if (i && digi[i] != digi[0]) moves = true;
		}
		if (moves) digi_n = 256;
	}
	if (nvol) vol_start = vols[nvol - 1].v;
}

static void play_period(void)
{
	nvol = 0;
	env_at = 0;
	c64_play();
	uint32_t period = c64_period_cycles();
	sid_env_run(&env, period > env_at ? period - env_at : 0);
	digi_snapshot(period);
	period_us = (uint32_t)((uint64_t)period * 1000000 / clock_hz);   /* a tune may change its speed */
}

/* The SIDKick: the menu's chip, or with AUTO the tune's (6581 unless it asks for an 8580) */
static bool tune_8580(void) { return settings.sid_auto ? ((tune.flags >> 4) & 3) == 2 : settings.sid8580; }

/* The pad's screen: the tune, its song, where it is in the list (pad.h) */
static void card(bool ok)
{
	static const char *const chip[] = {"", "6581", "8580", "6581 or 8580"};
	static const char *const video[] = {"", "PAL", "NTSC", "PAL or NTSC"};

	if (ok) pad_picture_later(1000);   /* a second in: the spectrum moves */
	else pad_picture_none();
	pad_card_begin();
	pad_card_line('K', "SID TUNES   %d of %d", cur + 1, ntunes);
	pad_card_line('T', "%s", tune.name[0] ? tune.name : "?");
	if (!ok) {
		pad_card_line('S', "Won't play: %s", err);
	} else {
		pad_card_line('S', "%s", tune.author[0] ? tune.author : "?");
		if (tune.released[0]) pad_card_line('L', "Released\t%s", tune.released);
		pad_card_line('L', "Song\t%d of %d", cur_song, tune.songs);
		const char *c = chip[(tune.flags >> 4) & 3], *v = video[(tune.flags >> 2) & 3];
		if (*c || *v) pad_card_line('L', "Made for\t%s%s%s", c, *c && *v ? ", " : "", v);
	}
	pad_card_line('H', "LEFT / RIGHT: the tune   %s", tune.songs > 1 ? "A: the next song" : "");
	pad_card_line('H', "START: next scene   MENU or SELECT: the menu");
	pad_card_send();
}

/* Start the current tune's song (0: its start song); false with err set */
static bool start(int song)
{
	playing = false;
	err[0] = 0;
	int r = sid_parse(file, file_size < C64_HEADER_MAX ? file_size : C64_HEADER_MAX, file_size, &tune);
	if (r) {
		snprintf(err, sizeof err, "%s", sid_strerror(r));
		if (net) snprintf(tune.name, sizeof tune.name, "%08lx", (unsigned long)list[order[cur]].crc);   /* its name there */
		else snprintf(tune.name, sizeof tune.name, "%.32s", store_label(store_nth("tunes/", order[cur])));
		printf("tune %d/%d: %s: %s\n", cur + 1, ntunes, tune.name, err);
		card(false);
		return false;
	}
	cur_song = song ? song : tune.start_song;
	card(true);   /* sent with the picture, a second in */
	c64_reset();
	sid_bus_model(tune_8580());
	viewer_sid_reset();
	c64_load(tune.load, file + tune.data_offset, tune.data_len);
	sid_env_reset(&env);
	nvol = 0;
	vol_start = 0;
	digi_n = 0;
	/* The tune's clock, known before init (c64_clock_hz() only after c64_start): its writes are timed by it */
	clock_hz = ((tune.flags >> 2) & 3) == 2 ? 1022727 : 985248;
	uint64_t t0 = time_us_64();
	period_start = t0 + LEAD_US;
	if (c64_start(&tune, cur_song) < 0) printf("tune: init didn't return; playing what it set up\n");
	busy_us += time_us_64() - t0;
	clock_hz = c64_clock_hz();
	period_us = (uint32_t)((uint64_t)c64_period_cycles() * 1000000 / clock_hz);
	next_us = period_start + period_us;
	playing = true;
	printf("tune %d/%d: %s by %s, song %d/%d, %s, %lu.%02lu Hz\n", cur + 1, ntunes, tune.name, tune.author, cur_song,
	       tune.songs, c64_mode_name(), (unsigned long)(100000000u / period_us / 100),
	       (unsigned long)(100000000u / period_us % 100));
	return true;
}

/* Shuffled (Fisher-Yates): left and right step through this order, so left goes back to the tune before */
static void shuffle(void)
{
	for (int i = 0; i < ntunes; i++) order[i] = (uint16_t)i;
	for (int i = ntunes - 1; i > 0; i--) {
		int j = (int)(get_rand_32() % (uint32_t)(i + 1));
		uint16_t t = order[i];
		order[i] = order[j];
		order[j] = t;
	}
	cur = 0;
}

/* ---- The server's tunes */

/* Nothing to play yet, on the pad's screen */
static void card_wait(const char *what)
{
	pad_picture_none();
	pad_card_begin();
	pad_card_line('K', "SID TUNES");
	pad_card_line('T', "%s", what);
	pad_card_line('X', "The tunes come from %s (make serve).", settings.server);
	pad_card_send();
}

static void net_fail(const char *why)
{
	fetch_stop();
	getting = ahead = -1;
	playing = false;
	snprintf(err, sizeof err, "%s", why);
	printf("tunes: %s: %s\n", settings.server, why);
	card_wait(why);
	retry_at = time_us_64() + RETRY_US;
	net = RETRY;
}

static void get(int place, uint8_t *at)
{
	char url[96];

	snprintf(url, sizeof url, "http://%s/tunes/%08lx", settings.server, (unsigned long)list[order[place]].crc);
	getting = place;
	getting_at = at;
	fetch_start(url, at, list[order[place]].size);
}

/* The one that was fetched is what the index says */
static bool got_it(void)
{
	const uint32_t size = list[order[getting]].size;

	return fetch_size() == size && store_crc(0, getting_at, size) == list[order[getting]].crc;
}

/* "SCOPE1 <files>", then "<bytes> <crc32> <name>" a line (tools/serve.py); text ends with a 0 */
static bool read_index(char *text)
{
	if (strncmp(text, "SCOPE1 ", 7)) return false;
	ntunes = 0;
	for (char *p = strchr(text, '\n'); p && p[1]; p = strchr(p, '\n')) {
		char *end;
		const uint32_t size = strtoul(++p, &end, 10);
		if (end == p || *end != ' ') return false;
		p = end + 1;
		const uint32_t crc = strtoul(p, &end, 16);
		if (end != p + 8) return false;
		p = end;
		if (!size || size > ARENA) continue;   /* no tune is so large */
		if (ntunes == LIST_MAX) {
			printf("tunes: only the first %d of the server's\n", LIST_MAX);
			break;
		}
		list[ntunes].size = size;
		list[ntunes++].crc = crc;
	}
	return true;
}

static void begin(const uint8_t *at)
{
	file = at;
	file_size = list[order[cur]].size;
	tried = false;
	net = READY;
	start(0);
}

/* The current tune: here already, on its way, or to fetch */
static void net_open(void)
{
	playing = false;
	if (ahead == cur) {
		ahead = -1;
		begin(ahead_at);
		return;
	}
	ahead = -1;
	if (getting != cur) get(cur, arena);
	net = TUNE;
}

static void net_poll(void)
{
	enum fetch_state s = FETCH_IDLE;

	if (net == INDEX || getting >= 0) s = fetch_poll();
	switch (net) {
	case WIFI:
		if (strcmp(timesync_state(), "CONNECTED")) return;
		char url[96];
		snprintf(url, sizeof url, "http://%s/tunes.txt", settings.server);
		fetch_start(url, arena, sizeof arena - 1);
		net = INDEX;
		return;
	case INDEX:
		if (s == FETCH_FAILED) net_fail(fetch_error());
		if (s != FETCH_DONE) return;
		arena[fetch_size()] = 0;
		if (!read_index((char *)arena)) { net_fail("no list of tunes there"); return; }
		if (!ntunes) { net_fail("no tunes there"); return; }
		printf("tunes: %d from %s\n", ntunes, settings.server);
		shuffle();
		net_open();
		return;
	case TUNE:
		if (s == FETCH_FAILED) net_fail(fetch_error());
		if (s != FETCH_DONE) return;
		if (!got_it()) { net_fail("a damaged tune"); return; }
		getting = -1;
		begin(getting_at);
		return;
	case READY:
		if (s == FETCH_DONE && got_it()) {
			ahead = getting;
			ahead_at = getting_at;
		}
		if (s == FETCH_DONE || s == FETCH_FAILED) getting = -1;   /* failed: once more when it is chosen */
		if (tried || ntunes < 2) return;
		tried = true;
		const int next = (cur + 1) % ntunes;
		const uint32_t size = list[order[next]].size;
		if (size + file_size <= sizeof arena) get(next, file == arena ? arena + sizeof arena - size : arena);
		return;
	case RETRY:
		if (time_us_64() >= retry_at) net = WIFI;
		return;
	default:
		return;
	}
}

/* The current tune, from wherever it comes */
static void open_tune(void)
{
	if (net) {
		net_open();
		return;
	}
	const struct store_file *f = store_nth("tunes/", order[cur]);
	file = store_data(f);
	file_size = f->size;
	start(0);
}

void tunes_enter(void)
{
	mode_ram(MODE_C64 | MODE_TUNES);
	playing = false;
	err[0] = 0;
	sid_bus_flush();   /* the SIDKick told its chip anew: it may have restarted meanwhile */
	getting = ahead = -1;
	if (settings.server[0]) {
		ntunes = 0;
		net = WIFI;
		card_wait("Looking for the tunes");
		return;
	}
	net = NO_SERVER;
	ntunes = store_count("tunes/");
	if (!ntunes) {
		printf("tunes: no server (@server), none in the flash (make tunes)\n");
		pad_picture_none();
		pad_card_begin();
		pad_card_line('K', "SID TUNES");
		pad_card_line('T', "No tunes");
		pad_card_line('X', "make serve in firmware/controller and @server here, or make tunes.");
		pad_card_send();
		return;
	}
	shuffle();
	open_tune();
}

void tunes_leave(void)
{
	if (net) fetch_stop();   /* it writes into the shared RAM */
	net = NO_SERVER;
	playing = false;
	c64_reset();
	sid_bus_fade();
	viewer_sid_reset();
}

void tunes_update(struct scope_input in)
{
	static struct scope_input prev;

	if (net) net_poll();
	if (ntunes && (net == NO_SERVER || net == TUNE || net == READY)) {
		/* A tune to the next: faded out, not flushed, which clicks (sid_bus.h) */
		if (in.left && !prev.left) { cur = (cur + ntunes - 1) % ntunes; sid_bus_fade(); open_tune(); }
		if (in.right && !prev.right) { cur = (cur + 1) % ntunes; sid_bus_fade(); open_tune(); }
		if (in.fire && !prev.fire && playing) { sid_bus_fade(); start(cur_song % tune.songs + 1); }
	}
	prev = in;
	if (!playing) return;
	sid_bus_model(tune_8580());   /* changed in the menu: at once, the tune plays on behind it */

	uint64_t t0 = time_us_64();
	/* Far behind (a flash write, a slow frame): skip ahead instead of racing */
	if (t0 > next_us + 200000) next_us = t0 + LEAD_US;
	for (int n = 0; n < MAX_PER_CALL && next_us <= t0 + LEAD_US; n++) {
		period_start = next_us;
		play_period();
		next_us += period_us;
	}
	busy_us += time_us_64() - t0;
}

void tunes_draw(struct scope_dl *dl, float dt)
{
	static struct scope_sound snd MODE_VAR(tunes);

	memset(&snd, 0, sizeof snd);
	if (net == WIFI) {
		const char *w = timesync_state();
		if (!strcmp(w, "CONNECTED")) snprintf(snd.hint, sizeof snd.hint, "LOADING");
		else snprintf(snd.hint, sizeof snd.hint, strcmp(w, "OFF") ? "WI-FI %s" : "NO WI-FI: @WIFI", w);
	} else if (net == INDEX || net == TUNE) {
		snprintf(snd.hint, sizeof snd.hint, "LOADING");
	} else if (!ntunes && !net) {
		snprintf(snd.hint, sizeof snd.hint, "NO TUNES: @SERVER");
	} else if (!playing) {
		snprintf(snd.hint, sizeof snd.hint, "%.39s", err);
	} else {
		snd.on = true;
		snd.mode = SCOPE_SND_TUNE;
		snd.chip8580 = tune_8580();   /* the chip it plays on */
		memcpy(snd.regs, c64_sid_regs(), 25);
		for (int i = 0; i < 3; i++) snd.env[i] = env.level[i];
		snd.digi_n = digi_n;
		memcpy(snd.digi, digi, sizeof snd.digi);
		snd.digi_rate = 22050;
		snprintf(snd.name, sizeof snd.name, "%s", tune.name);
		if (tune.songs > 1) snprintf(snd.author, sizeof snd.author, "%s  %d/%d", tune.author, cur_song, tune.songs);
		else snprintf(snd.author, sizeof snd.author, "%s", tune.author);
	}
	scope_scene_sound(dl, &snd, dt);
}

int tunes_load(void)
{
	static uint64_t last;
	uint64_t now = time_us_64(), b = busy_us;
	int pct = last && now > last ? (int)(b * 100 / (now - last)) : 0;

	busy_us = 0;
	last = now;
	return pct;
}
