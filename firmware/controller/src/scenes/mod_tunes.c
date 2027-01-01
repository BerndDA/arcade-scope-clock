/* MOD TUNES, see mod_tunes.h. digi_play.c asks for samples 40 ms ahead, from the main loop, so nothing here runs beside
 * anything else. It plays from the first song on until the scene is left, silent between two songs: the way out of the
 * SIDKick's DAC mode takes half a second. */
#include "mod_tunes.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "dac_menu.h"
#include "keep.h"
#include "sfile.h"
#include "digi_play.h"
#include "pico/stdlib.h"
#include "files.h"
#include "remote.h"
#include "settings.h"
#include "sid_bus.h"
#include "song.h"
#include "stick.h"
#include "told.h"

#define MOD_ROOM (162 * 1024)   /* the largest file; tools/serve.py knows it, too */
#define LEAD_US 40000           /* as the radio: a pass with the menu takes up to 28 ms */
#define FADE 6                  /* seconds, while the song begins again */
#define LOUD 0.5f               /* two channels at their loudest fill it; what is louder turns the song down */

static int cur;                 /* the song: its place in the list */
static enum { NONE, FETCH, BAD, PLAY } state;
static bool on;                 /* digi_play has our samples */
static struct { uint8_t room[MOD_ROOM] __attribute__((aligned(8))); struct song song; } mem MODE_VAR(mod);      /* (the USB stick's memory goes behind a file) */
#define room mem.room
_Static_assert(sizeof mem.song >= STICK_LEAST, "no room for the stick's memory beside the largest file");
static float loud;
static uint32_t length;         /* samples; the fading begins there */
static struct digi_opts opts;
/* The SIDKick plays (by_sidkick): no file comes here, so what it tells and the stick's memory have the room */
#define its (*(struct told *)room)
#define STICK_AT 4096u
_Static_assert(sizeof(struct told) <= STICK_AT && STICK_AT + STICK_MEM <= MOD_ROOM, "room for both");
#define NO_STICK_US 2500000u    /* it waits for one: there is none */
#define SLOW_STICK_US 12000000u /* there is one that starts */
static bool by_sidkick, asked;  /* asked: for the chosen song */
static uint8_t which;           /* another for each new start */
static uint32_t asked_us;
static struct { uint32_t us, samples, slowest; } took;

void mod_tunes_choose(int i) { if (i >= 0) cur = i; }     /* (remote.c looks whether it is there) */

static int samples(float *buf, int max, uint32_t *hz)
{
	*hz = opts.rate;
	if (state != PLAY) return 0;
	const uint32_t from = time_us_32();
	song_run(&mem.song, buf, max);
	float gain = loud;
	const uint32_t played = song_played(&mem.song);
	if (played > length) {
		const float gone = (float)(played - length) / (float)(FADE * opts.rate);
		gain *= gone < 1.0f ? 1.0f - gone : 0.0f;
	}
	for (int i = 0; i < max; i++) {
		const float a = fabsf(buf[i]);
		if (a * loud > 1.0f) {          /* never up again: the song keeps its louder and quieter parts */
			gain *= 1.0f / (a * loud);
			loud = 1.0f / a;
		}
		buf[i] *= gain;
	}
	const uint32_t us = time_us_32() - from;
	took.us += us;
	took.samples += (uint32_t)max;
	if (us > took.slowest) took.slowest = us;
	return max;
}
static void stopped(void) { on = false; }

static const char *title(void) { const char *const t = by_sidkick ? its.title : song_title(&mem.song); return t[0] ? t : "?"; }
static uint32_t seconds(void) { return by_sidkick ? (uint32_t)its.s.length - FADE : length / opts.rate; }

static void card(void)
{
	pad_picture_later(500);
	pad_card_begin();
	pad_card_line('K', "MOD TUNES   %d of %d", cur + 1, remote_count());
	pad_card_line('T', "%s", title());
	pad_card_line('L', "Channels\t%d", by_sidkick ? its.s.channels : song_channels(&mem.song));
	pad_card_line('L', "Length\t%lu:%02lu", (unsigned long)(seconds() / 60), (unsigned long)(seconds() % 60));
	pad_card_line('H', "LEFT / RIGHT: the song   A: from its start");
	pad_card_line('H', "START: next scene   MENU or SELECT: the menu");
	pad_card_send();
}

/* No song: why, on the pad's screen */
static void card_wait(const char *what)
{
	pad_picture_none();
	pad_card_begin();
	pad_card_line('K', "MOD TUNES");
	pad_card_line('T', "%s", what);
	if (files_or_stick()) pad_card_line('X', "The songs come from %s.", files_name());
	else pad_card_line('X', "make serve in firmware/controller on the Mac, and @server here.");
	pad_card_send();
}

/* The chosen file is here */
static void begin(void)
{
	uint32_t size;
	const uint8_t *const file = remote_file(&size);

	cur = remote_place();
	if (!song_load(&mem.song, file, size, opts.rate)) {
		state = BAD;                    /* until another is chosen */
		printf("mod: %d/%d isn't a song\n", cur + 1, remote_count());
		card_wait("Not a song");
		return;
	}
	length = song_length(&mem.song);
	loud = LOUD;
	state = PLAY;
	card();
	printf("mod: %d/%d: %s, %d channels, %lu s, %lu KB\n", cur + 1, remote_count(), song_title(&mem.song), song_channels(&mem.song), (unsigned long)(length / opts.rate), (unsigned long)(size / 1024));
}

/* ---- By the SIDKick */
static void ask_sidkick(void)
{
	cur = remote_place();
	which++;
	asked = true;
	asked_us = time_us_32();
	memset(&its, 0, sizeof its);          /* (TOLD_LOADS) */
	state = FETCH;
}

/* It can't: as if it weren't there, the song comes here */
static void by_ourselves(const char *why)
{
	printf("mod: not by the SIDKick: %s\n", why);
	stick_stop();
	sid_bus_does(SID_BUS_CHIP);
	by_sidkick = asked = false;
	state = FETCH;                          /* (a session that is open goes on, for the files) */
	remote_start("mod", false, cur, room, sizeof room);
	remote_sessions(sizeof mem.song);
}

static void sidkick_poll(void)
{
	static const char *const why[] = {[SFILE_NO_DISK] = "the stick doesn't answer", [SFILE_NO_FAT] = "no FAT on the stick", [SFILE_NO_FILE] = "the song isn't on the stick",
		[SFILE_BROKEN] = "the stick stopped while reading"};
	char name[SFILE_NAME];
	bool news;

	if (!asked) return;
	if (!keep_ready()) {                    /* it starts, or the menu had it */
		if (!keep_expected()) by_ourselves("no stick");
		asked_us = time_us_32();
		if (state == PLAY) state = FETCH;       /* then from its start */
		return;
	}
	keep_goes_on();
	sid_bus_does(SID_BUS_SONG);
	stick_memory(room + STICK_AT, STICK_MEM);
	snprintf(name, sizeof name, FILES_STICK_FOLDER "/mod/%08lx", (unsigned long)remote_crc());
	const uint8_t how = (uint8_t)((settings.sound_off ? SFILE_PAUSED : 0) | (dac_led_on(DAC_MOD) ? 0 : SFILE_DARK));
	if (stick_song(name, which, (uint8_t)sid_bus_volume(), how, &its, &news) == STICK_FAILED) {
		by_ourselves(stick_error());
		return;
	}
	if (!news) return;
	const uint32_t waits = time_us_32() - asked_us;
	switch (its.state) {
	case TOLD_LOADS:
		if ((its.result == SFILE_WAIT && waits > NO_STICK_US) || waits > SLOW_STICK_US) { keep_none(); by_ourselves("no USB stick"); }
		return;
	case TOLD_NOT:
		if (its.result <= SFILE_NO_FAT) keep_none();
		by_ourselves(its.result < sizeof why / sizeof *why && why[its.result] ? why[its.result] : "?");
		return;
	case TOLD_NO_SONG:
		if (state == BAD) return;
		state = BAD;
		printf("mod: %d/%d isn't a song\n", cur + 1, remote_count());
		card_wait("Not a song");
		return;
	case TOLD_ENDED:
		if (state != PLAY) return;      /* (the one before) */
		if (remote_count() > 1) remote_step(1);
		ask_sidkick();
		return;
	default:
		if (state == PLAY || (its.state == TOLD_WAITS && !settings.sound_off)) return;
		state = PLAY;
		card();
		printf("mod: %d/%d: %s, %d channels, %lu s, by the SIDKick, after %lu ms\n", cur + 1, remote_count(), title(), its.s.channels, (unsigned long)seconds(), (unsigned long)(waits / 1000));
	}
}

static void step(int by)
{
	if (!remote_listed()) return;
	if (by_sidkick) {
		remote_step(by);
		ask_sidkick();
		return;
	}
	state = FETCH;                          /* silent: its file goes */
	const bool here = remote_step(by);
	cur = remote_place();
	if (here) begin();
}

static void poll_server(void)
{
	const enum remote_state was = remote_state();

	uint32_t n;
	if (remote_poll()) {
		if (by_sidkick && !remote_file(&n)) ask_sidkick();
		else begin();
	}
	if (by_sidkick && !keep_expected() && !asked) by_sidkick = false;       /* (remote.c goes on without it) */
	if (remote_state() == REMOTE_FAILED && was != REMOTE_FAILED) {
		state = FETCH;
		card_wait(remote_error());
	}
}

static void enter(bool attract)
{
	(void)attract;
	memset(&took, 0, sizeof took);
	digi_opts_parse(&opts, "");             /* the radio's: 44.1 kHz on the SIDKick's DAC, 32 on a SID */
	opts.lead_us = LEAD_US;
	state = FETCH;
	on = false;
	remote_start("mod", false, cur, room, sizeof room);
	remote_sessions(sizeof mem.song);
	by_sidkick = keep_expected();
	asked = false;
	if (by_sidkick) remote_names();
	card_wait(files_or_stick() ? "Looking for the songs" : "No server");
}

static void leave(void)
{
	state = NONE;
	if (by_sidkick) keep_leave();
	by_sidkick = asked = false;
	if (on) digi_stop();
	remote_stop();
}

static void update(bool paused, struct scope_input in, struct pad_state pad)
{
	static struct scope_input prev;

	(void)pad;
	if (paused) in = (struct scope_input){0};       /* the song plays on behind the menu */
	poll_server();
	if (by_sidkick) sidkick_poll();
	if (in.left && !prev.left) step(-1);
	else if (in.right && !prev.right) step(1);
	else if (in.fire && !prev.fire && state == PLAY) {
		if (by_sidkick) ask_sidkick();
		else begin();
	}
	else if (!by_sidkick && state == PLAY && song_played(&mem.song) >= length + FADE * opts.rate) {
		if (remote_count() > 1) step(1);
		else begin();
	}
	prev = in;
	if (by_sidkick) return;
	if (on && remote_wants_stick()) digi_stop();    /* the SIDKick is for that now */
	if (settings.sound_off) {                       /* the song waits */
		if (on) digi_stop();
	} else if (state == PLAY && !on) {
		on = true;
		opts.dark = !dac_led_on(DAC_MOD);
		opts.fine = sid_bus_more() && !keep_expected();         /* (else it is needed for the stick soon) */
		opts.order = opts.fine;
		digi_play(samples, &opts, stopped);
		printf("mod: on %s at %lu Hz\n", digi_opts_name(&opts), (unsigned long)opts.rate);
	}
}

static void draw(struct scope_dl *dl)
{
	static struct scope_mod s MODE_VAR(mod);
	static char hint[48];

	memset(&s, 0, sizeof s);
	if (by_sidkick && state == PLAY) s = its.s;
	if (state == FETCH) {
		remote_hint(hint, sizeof hint);
		s.state = hint;
	}
	else if (state == BAD) s.state = "NOT A SONG";
	else if (settings.sound_off) s.state = "SOUND OFF";
	s.title = state == PLAY ? title() : "";
	s.index = cur + 1;
	s.count = remote_count();
	if (state == PLAY && !by_sidkick) {
		song_picture(&mem.song, &s);
		s.seconds = (int)(song_played(&mem.song) / opts.rate);
		s.length = (int)(length / opts.rate) + FADE;
	}
	scope_scene_mod(dl, &s);
}

static const char *stats(void)
{
	static char s[220];
	struct digi_stats ds;
	struct sid_bus_stats sb;

	if (by_sidkick && state == PLAY) {
		snprintf(s, sizeof s, "the SIDKick plays it, its core 1 busy %d %%, its sound late %d times", its.busy, its.late);
		return s;
	}
	if (!on) return "";
	digi_get_stats(&ds);
	sid_bus_get_stats(&sb, true);
	const float sound = (float)took.samples * 1e6f / (float)opts.rate;
	snprintf(s, sizeof s, "mixing takes %d per mille of core 0, at most %lu us at once; %lu gaps (%lu us); bus: %lu writes, latest %lu us late, %lu waiting at most, %lu dropped",
	         sound > 0.0f ? (int)((float)took.us * 1000.0f / sound) : 0, (unsigned long)took.slowest, (unsigned long)ds.gaps, (unsigned long)ds.gap_us,
	         (unsigned long)sb.writes, (unsigned long)sb.late_max, (unsigned long)sb.queued_max, (unsigned long)sb.dropped);
	memset(&took, 0, sizeof took);
	return s;
}

bool mod_tunes_by_sidkick(void) { return by_sidkick && asked; }

static bool there(void) { return files_or_stick(); }

const struct mode mod_tunes_mode = {
	.parts = MODE_MOD | MODE_REMOTE,
	.there = there,
	.enter = enter,
	.leave = leave,
	.update = update,
	.draw = draw,
	.stats = stats,
	.menu = &mod_menu,
};
