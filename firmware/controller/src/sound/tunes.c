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
 * The tunes are on the USB stick or the server (@server): remote.c fetches them, in a shuffled order. From the stick
 * several at once, as the SIDKick is no SID meanwhile: about 4 s of silence every ten tunes.
 */
#include "tunes.h"

#include <stdio.h>
#include <string.h>

#include "c64.h"
#include "pad.h"
#include "pico/stdlib.h"
#include "files.h"
#include "notes.h"
#include "remote.h"
#include "settings.h"
#include "mode.h"
#include "sid_bus.h"
#include "sid_env.h"
#include "sound.h"
#include "viewer.h"

#define MAX_VOL      512   /* volume writes per period kept for the digi picture */
#define MAX_PER_CALL 16    /* play calls in one frame at most (a 16x multi-speed tune at 50 Hz frames) */
#define LEAD_US      25000 /* the emulator runs this far ahead of the sound */

static int ntunes;               /* 0: no list yet */
static const uint8_t *file;      /* the current tune's */
static uint32_t file_size;

static int cur, cur_song = 1;   /* cur: the place in the list */
static bool playing;
static bool comes;              /* the tune is here, and starts when the SIDKick is a SID again */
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
		snprintf(tune.name, sizeof tune.name, "%08lx", (unsigned long)remote_crc());   /* its name there */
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

/* Nothing to play yet, on the pad's screen */
static void card_wait(const char *what)
{
	pad_picture_none();
	pad_card_begin();
	pad_card_line('K', "SID TUNES");
	pad_card_line('T', "%s", what);
	if (files_or_stick()) pad_card_line('X', "The tunes come from %s.", files_name());
	else pad_card_line('X', "make serve in firmware/controller on the Mac, and @server here.");
	pad_card_send();
}

/* The current tune, which is here */
static void open_tune(void)
{
	cur = remote_place();
	ntunes = remote_count();
	file = remote_file(&file_size);
	playing = false;
	comes = true;
}

static void begin(void)
{
	if (!comes || !sid_bus_up()) return;
	comes = false;
	sound_pause();          /* the session had them on again (keep.c) */
	start(0);
}

/* A tune to the next: faded out, not flushed, which clicks (sid_bus.h) */
static void step(int by)
{
	if (!remote_listed()) return;
	sid_bus_fade();
	playing = comes = false;
	if (remote_step(by)) open_tune();
}

/* ---- its own menu */
static bool classics, playing_classics;  /* chosen; and what the list was asked for with */
bool tunes_classics(void) { return classics; }
void tunes_choose(bool c) { classics = c; }

static const char *menu_value(int i) { (void)i; return classics ? "CLASSICS" : "ALL"; }
static void menu_change(int i, int dir)
{
	(void)i; (void)dir;
	classics = !classics;
	notes_option(NOTE_TUNES);
}
static const char *const menu_labels[] = {"TUNES"};
static const char *const menu_help[] = {
	"ALL: HVSC, 60000 TUNES AT RANDOM",
	"CLASSICS: YOUR OWN FEW",
	"",
	"L/R: ANOTHER TUNE",
	"A: THE TUNE'S NEXT SONG", NULL};
const struct menu_app tunes_menu = {.title = "SID TUNES", .n = 1, .labels = menu_labels, .value = menu_value, .change = menu_change, .help = menu_help};

static void look(void)
{
	playing_classics = classics;
	remote_start("tunes", true, -1, NULL, 0);
	remote_further(!classics);
	remote_sessions(0);
	card_wait(files_or_stick() ? "Looking for the tunes" : "No server");
}

static void poll_server(void)
{
	if (classics != playing_classics) {     /* changed in the menu, or the notes came */
		sid_bus_fade();
		playing = comes = false;
		remote_stop();
		look();
	}
	const enum remote_state was = remote_state();

	if (remote_poll()) open_tune();
	if (remote_state() != REMOTE_FAILED || was == REMOTE_FAILED) return;
	playing = comes = false;
	card_wait(remote_error());
}

void tunes_enter(void)
{
	mode_ram(MODE_C64 | MODE_TUNES | MODE_REMOTE | MODE_REMOTE_BUF);
	playing = comes = false;
	err[0] = 0;
	sid_bus_flush();   /* the SIDKick told its chip anew: it may have restarted meanwhile */
	ntunes = 0;
	look();
}

void tunes_leave(void)
{
	remote_stop();
	playing = comes = false;
	c64_reset();
	sid_bus_fade();
	viewer_sid_reset();
}

void tunes_update(struct scope_input in)
{
	static struct scope_input prev;

	poll_server();
	if (in.left && !prev.left) step(-1);
	if (in.right && !prev.right) step(1);
	if (in.fire && !prev.fire && playing) { sid_bus_fade(); start(cur_song % tune.songs + 1); }
	prev = in;
	begin();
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
	if (remote_state() != REMOTE_READY) {
		remote_hint(snd.hint, sizeof snd.hint);
	} else if (comes) {
		snprintf(snd.hint, sizeof snd.hint, "LOADING");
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
