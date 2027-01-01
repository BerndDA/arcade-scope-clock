/* MOD TUNES, see mod_tunes.h. digi_play.c asks for samples 40 ms ahead, from the main loop, so nothing here runs beside
 * anything else. It plays from the first song on until the scene is left, silent between two songs: the way out of the
 * SIDKick's DAC mode takes half a second. */
#include "mod_tunes.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "dac_menu.h"
#include "digi_play.h"
#include "pico/stdlib.h"
#include "files.h"
#include "remote.h"
#include "settings.h"
#include "sid_bus.h"
#include "song.h"
#include "stick.h"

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

static void card(void)
{
	pad_picture_later(500);
	pad_card_begin();
	pad_card_line('K', "MOD TUNES   %d of %d", cur + 1, remote_count());
	pad_card_line('T', "%s", song_title(&mem.song)[0] ? song_title(&mem.song) : "?");
	pad_card_line('L', "Channels\t%d", song_channels(&mem.song));
	pad_card_line('L', "Length\t%lu:%02lu", (unsigned long)(length / opts.rate / 60), (unsigned long)(length / opts.rate % 60));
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

static void step(int by)
{
	if (!remote_listed()) return;
	state = FETCH;                          /* silent: its file goes */
	const bool here = remote_step(by);
	cur = remote_place();
	if (here) begin();
}

static void poll_server(void)
{
	const enum remote_state was = remote_state();

	if (remote_poll()) begin();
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
	card_wait(files_or_stick() ? "Looking for the songs" : "No server");
}

static void leave(void)
{
	state = NONE;
	if (on) digi_stop();
	remote_stop();
}

static void update(bool paused, struct scope_input in, struct pad_state pad)
{
	static struct scope_input prev;

	(void)pad;
	if (paused) in = (struct scope_input){0};       /* the song plays on behind the menu */
	poll_server();
	if (in.left && !prev.left) step(-1);
	else if (in.right && !prev.right) step(1);
	else if (in.fire && !prev.fire && state == PLAY) begin();
	else if (state == PLAY && song_played(&mem.song) >= length + FADE * opts.rate) {
		if (remote_count() > 1) step(1);
		else begin();
	}
	prev = in;
	if (on && remote_wants_stick()) digi_stop();    /* the SIDKick is for that now */
	if (settings.sound_off) {                       /* the song waits */
		if (on) digi_stop();
	} else if (state == PLAY && !on) {
		on = true;
		opts.dark = !dac_led_on(DAC_MOD);
		digi_play(samples, &opts, stopped);
		printf("mod: on %s at %lu Hz\n", digi_opts_name(&opts), (unsigned long)opts.rate);
	}
}

static void draw(struct scope_dl *dl)
{
	static struct scope_mod s MODE_VAR(mod);
	static char hint[48];

	memset(&s, 0, sizeof s);
	if (state == FETCH) {
		remote_hint(hint, sizeof hint);
		s.state = hint;
	}
	else if (state == BAD) s.state = "NOT A SONG";
	else if (settings.sound_off) s.state = "SOUND OFF";
	s.title = state == PLAY ? song_title(&mem.song)[0] ? song_title(&mem.song) : "?" : "";
	s.index = cur + 1;
	s.count = remote_count();
	if (state == PLAY) {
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
