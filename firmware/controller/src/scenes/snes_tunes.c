/* SNES TUNES, see snes_tunes.h.
 *
 * As SID TUNES it runs 25 ms ahead, and every write goes to the bus with its due time. First the song's whole sound RAM
 * goes there, 1.7 s, in which the song waits; then its registers, and the program starts.
 *
 * The songs are in the flash, a game's together (salbum.h), or with a server in the settings (@server) there, each its
 * .spc: remote.c fetches it to where it plays, its 64 KB into the sound RAM. So there is no room for the next one, and
 * the same one again has to be fetched again. */
#include "snes_tunes.h"

#include <stdio.h>
#include <string.h>

#include "pico/stdlib.h"
#include "remote.h"
#include "salbum.h"
#include "settings.h"
#include "sid_bus.h"
#include "slink.h"
#include "sound.h"
#include "store.h"
#include "svoices.h"
#include "viewer.h"

#define STEP 534u               /* samples in a frame of the bus, */
#define STEP_US 16688u          /* and its time */
#define LEAD_US 25000           /* so far ahead: with the RAM's 700 writes a frame some 1,800 of the queue's 2,048 */
#define SETTLE_US 50000         /* after the SIDKick is up */
#define SECONDS 150             /* a file that doesn't say its length, */
#define FADE_MS 8000            /* and then */

static int cur;                 /* the song, over all albums; the server's: its place in the list */
static bool remote;             /* the server's */
static enum { NONE, FETCH, MUTED, WAIT, LOAD, PLAY } state;     /* FETCH: remote.c has it, or tries */
static struct stune tune MODE_VAR(spc);
static struct slink_tx tx MODE_VAR(spc);
static uint8_t file[STUNE_FILE] MODE_VAR(spc);  /* a .spc: its head, */
static uint8_t *const ram = file + 0x100;       /* the sound RAM, and the chip's registers, read before it plays */
static struct svoices voices MODE_VAR(spc);
static uint8_t struck;          /* voices, since the last picture */
static uint64_t next_us, up_us; /* the next frame's time; since when the SIDKick is up */
static uint32_t base_us, base_t, t;     /* the frame's time; its first sample; the song's time in samples */
static int todo;                /* lines of the RAM at the start */
static int8_t volume[4];        /* the song's own $0C, $1C, $2C, $3C */
static int gain;                /* 256: as it is */
static struct { uint32_t n, sum, max, slips; } took;

int snes_tunes_count(void)
{
	int n = 0;
	const struct store_file *f;
	for (int k = 0; (f = store_nth("spc/", k)); k++) n += salbum_songs(store_data(f), f->size);
	return n;
}

/* Song i: its album, and its number there */
static const struct store_file *find(int i, int *song)
{
	const struct store_file *f;
	for (int k = 0; i >= 0 && (f = store_nth("spc/", k)); k++) {
		const int n = salbum_songs(store_data(f), f->size);
		if (i < n) { *song = i; return f; }
		i -= n;
	}
	return NULL;
}

bool snes_tunes_name(int i, const char **title, const char **game)
{
	int k;
	const struct store_file *f = find(i, &k);
	if (!f) return false;
	const char *const head = (const char *)salbum_head(store_data(f), k);
	*title = head + 0x2E;
	*game = head + 0x4E;
	return true;
}

void snes_tunes_choose(int i) { if (i >= 0 && (settings.server[0] || i < snes_tunes_count())) cur = i; }     /* (remote.c looks at the server's) */

static int count(void) { return remote ? remote_count() : snes_tunes_count(); }

static void to_sid(uint32_t us, uint8_t reg, uint8_t val) { sid_bus_queue(us, SID_BUS_CMD | reg, val); }

static uint8_t faded(int k) { return (uint8_t)(int8_t)(volume[k] * gain / 256); }
static void told(uint32_t at, uint8_t adr, uint8_t val)
{
	if ((adr & 0xCF) == 0x0C) {     /* the volumes of all of it, and of the echo */
		volume[adr >> 4] = (int8_t)val;
		val = faded(adr >> 4);
	}
	if (adr == 0x4C) svoices_strike(&voices, val);
	slink_dsp(&tx, base_us + (at - base_t) * STEP_US / STEP, adr, val);
}

static uint32_t length(void) { return (tune.seconds ? tune.seconds : SECONDS) * 32000u; }
static uint32_t fade(void) { return (tune.seconds ? tune.fade_ms : FADE_MS) * 32u; }

static void card(int n)
{
	pad_picture_later(100);
	pad_card_begin();
	pad_card_line('K', "SNES TUNES   %d of %d", cur + 1, n);
	pad_card_line('T', "%s", tune.title[0] ? tune.title : "?");
	pad_card_line('S', "%s", tune.game[0] ? tune.game : "?");
	if (tune.artist[0]) pad_card_line('L', "By\t%s", tune.artist);
	pad_card_line('H', "LEFT / RIGHT: the song   A: the next game");
	pad_card_line('H', "START: next scene   MENU or SELECT: the menu");
	pad_card_send();
}

/* The song is in the RAM: from its start */
static void begin(void)
{
	const int n = count();

	tune.out = told;
	gain = 256;
	t = 0;
	svoices_start(&voices);
	state = WAIT;
	up_us = 0;
	card(n);
	printf("snes: %d/%d: %s, %s, %lu s\n", cur + 1, n, tune.title, tune.game, (unsigned long)(length() / 32000));
}

static void hush(void) { if (state == LOAD || state == PLAY) slink_command(&tx, tx.last, SLINK_RESET); }

/* The server's: this many further, 0: the same again. The chip is quiet meanwhile */
static void fetch(int by)
{
	if (!remote_listed()) return;
	hush();
	state = FETCH;
	tune.title[0] = tune.game[0] = 0;
	t = 0;
	svoices_start(&voices);
	remote_step(by);        /* (never here at once: no room for a second one) */
	cur = remote_place();
}

static void fetched(void)
{
	uint32_t size;

	cur = remote_place();
	if (!stune_is(remote_file(&size), size)) {
		printf("snes: %d/%d isn't a song\n", cur + 1, remote_count());
		return;                 /* "LOADING" stays, until another is chosen */
	}
	stune_begin(&tune, file, file + 0x10100, size >= STUNE_FILE ? file + 0x101C0 : NULL, ram);
	begin();
}

/* No song: why, on the pad's screen */
static void card_wait(const char *what)
{
	pad_picture_none();
	pad_card_begin();
	pad_card_line('K', "SNES TUNES");
	pad_card_line('T', "%s", what);
	pad_card_line('X', "The songs come from %s (make serve).", settings.server);
	pad_card_send();
}

static void poll_server(void)
{
	const enum remote_state was = remote_state();

	if (remote_poll()) fetched();
	if (remote_state() == REMOTE_FAILED && was != REMOTE_FAILED) card_wait(remote_error());
}

/* The song `cur` from its start */
static void start(void)
{
	int k = 0;

	if (remote) {
		fetch(0);
		return;
	}
	const struct store_file *f = find(cur, &k);
	state = NONE;
	if (f && salbum_load(&tune, store_data(f), f->size, k, ram)) begin();
}

static int waiting(void)
{
	int n = tx.busy;
	for (int k = 0; k < 64; k++) n += __builtin_popcount(tx.todo[k]);
	return n;
}

/* A frame of the bus: the RAM's changes, and what the song does in it */
static void frame(void)
{
	base_us = (uint32_t)next_us;
	base_t = t;
	slink_frame(&tx, base_us, STEP_US, spc_dirty);
	if (state == PLAY) {
		if (!t) stune_registers(&tune);
		if (t > length()) {
			const uint32_t gone = t - length(), all = fade();
			gain = gone >= all ? 0 : (int)(256 - gone / (all / 256 + 1));
			for (int k = 0; k < 4; k++) slink_dsp(&tx, base_us, (uint8_t)(k << 4 | 0x0C), faded(k));
		}
		t += STEP;
		stune_run(&tune, t);
		svoices_look(&voices, &tune.chip, t);
		for (int i = 0; i < 8; i++) struck |= (uint8_t)(voices.v[i].struck << i);
	}
	slink_until(&tx, base_us + STEP_US - 1);
	if (state == LOAD && !waiting()) state = PLAY;
	next_us += STEP_US;
}

static void step(int dir)
{
	if (remote) {
		fetch(dir);
		return;
	}
	const int n = snes_tunes_count();
	if (!n) return;
	cur = (cur + dir + n) % n;
	start();
}

static void next_game(void)
{
	int k, n;
	if (remote) {
		fetch(remote_next_group());
		return;
	}
	const struct store_file *const f = find(cur, &k);
	if (!f) return;
	n = salbum_songs(store_data(f), f->size);
	step(n - k);
}

static void enter(bool attract)
{
	(void)attract;
	struct sid_bus_stats before;

	memset(&took, 0, sizeof took);
	sid_bus_get_stats(&before, true);       /* the numbers from here on */
	sound_pause();
	viewer_sid_reset();             /* (the page can't play this) */
	remote = settings.server[0];
	if (remote) {
		sid_bus_snes(true);
		state = FETCH;
		remote_start("spc", false, cur, file, sizeof file);
		card_wait("Looking for the songs");
		return;
	}
	const int n = snes_tunes_count();
	if (cur >= n) cur = 0;
	if (!n) printf("snes: no songs in the flash (make snes-tunes)\n");
	sid_bus_snes(n > 0);
	start();
}

static void leave(void)
{
	state = NONE;
	remote_stop();
	sid_bus_snes(false);            /* drops what is queued; the SID in half a second */
	sound_resume();
}

static void update(bool paused, struct scope_input in, struct pad_state pad)
{
	static struct scope_input prev;
	const uint64_t now = time_us_64();

	(void)pad;
	if (paused) in = (struct scope_input){0};       /* the song plays on behind the menu */
	if (remote) poll_server();
	if (in.left && !prev.left) step(-1);
	else if (in.right && !prev.right) step(1);
	else if (in.fire && !prev.fire) next_game();
	else if (state == PLAY && t >= length() + fade()) step(1);
	prev = in;
	if (state == NONE || state == FETCH) return;
	if (settings.sound_off) {                       /* the song waits, and begins again */
		hush();
		state = MUTED;
		return;
	}
	if (state == MUTED) {
		start();
		if (state != WAIT) return;
	}
	if (state == WAIT) {
		if (!sid_bus_up()) { up_us = 0; return; }
		if (!up_us) up_us = now;
		if (now - up_us < SETTLE_US) return;
		next_us = now + LEAD_US;                /* behind what the last song still has in the queue */
		if ((int32_t)(tx.last - (uint32_t)next_us) > 0 && tx.last - (uint32_t)next_us < 100000) next_us += tx.last - (uint32_t)next_us;
		slink_start(&tx, ram, to_sid, (uint32_t)next_us);
		slink_all(&tx, (uint32_t)next_us, NULL, 0);
		memset(spc_dirty, 0, 64 * sizeof spc_dirty[0]);
		todo = waiting();
		next_us += 1000;
		state = LOAD;
	}
	if (now > next_us + 200000) {                   /* far behind (a flash write): from here on */
		next_us = now + LEAD_US;
		took.slips++;
	}
	while (next_us <= now + LEAD_US) {
		const uint64_t t0 = time_us_64();
		const bool plays = state == PLAY;
		frame();
		const uint32_t us = (uint32_t)(time_us_64() - t0);
		if (!plays) continue;
		took.n++;
		took.sum += us;
		if (us > took.max) took.max = us;
	}
}

static void draw(struct scope_dl *dl)
{
	struct scope_snes s = {0};

	static char hint[48];

	if (state == NONE) s.state = "NO SONGS: MAKE SNES-TUNES";
	else if (state == FETCH) {
		remote_hint(hint, sizeof hint);
		s.state = hint;
	}
	else if (state == MUTED) s.state = "SOUND OFF";
	else if (state != PLAY) s.state = "LOADING";
	s.loaded = state == LOAD && todo ? 1.0f - (float)waiting() / (float)todo : state == WAIT ? 0.0f : -1.0f;
	s.title = tune.title;
	s.game = tune.game;
	s.index = cur + 1;
	s.count = count();
	s.seconds = (int)(t / 32000);
	s.length = (int)((length() + fade()) / 32000);
	s.now = (float)t / 32000.0f;
	for (int i = 0; i < 8; i++) {
		const struct svoice *const v = &voices.v[i];
		s.voice[i] = (struct scope_snes_voice){v->note, v->level * (float)gain / 256.0f, v->pan, struck >> i & 1};
	}
	struck = 0;
	scope_scene_snes(dl, &s);
}

static const char *stats(void)
{
	static char s[200];
	struct sid_bus_stats sb;

	if (state == NONE || state == FETCH) return "";
	sid_bus_get_stats(&sb, true);
	snprintf(s, sizeof s, "a frame of the song takes %lu us, at most %lu, of %u, %lu times fell behind; bus: %lu writes, latest %lu us late, %lu waiting at most, %lu dropped",
	         (unsigned long)(took.n ? took.sum / took.n : 0), (unsigned long)took.max, STEP_US, (unsigned long)took.slips,
	         (unsigned long)sb.writes, (unsigned long)sb.late_max, (unsigned long)sb.queued_max, (unsigned long)sb.dropped);
	memset(&took, 0, sizeof took);
	return s;
}

static bool there(void)
{
#ifdef SID_KICK
	return settings.server[0] || snes_tunes_count() > 0;
#else
	return false;           /* a real SID can't be a SNES */
#endif
}

const struct mode snes_tunes_mode = {
	.parts = MODE_SPC | MODE_REMOTE,
	.there = there,
	.enter = enter,
	.leave = leave,
	.update = update,
	.draw = draw,
	.stats = stats,
};
