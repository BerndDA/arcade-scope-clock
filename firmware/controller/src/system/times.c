/* What the games keep, between the server, the gamepad's card and them, see times.h
 *
 * Both places keep a copy, 2048 bytes and a generation behind them (4 bytes, 0 in a file without). Each is looked at
 * before anything is stored there; the newest wins, on the pad's side if they are of the same age. What was just played
 * is newer than all that is found, unless it was played with nothing known: then what is found is more. The one written
 * over stays beside it as NAME-old (files.cpp, serve.py). */
#include "times.h"

#include <stdio.h>
#include <string.h>

#include "fetch.h"
#include "files.h"
#include "pico/stdlib.h"
#include "settings.h"
#include "timesync.h"

#define AGAIN_US 5000000
#define SELDOM_US 30000000      /* after three tries */
#define FILE_BYTES (CARRY_BYTES + 4)
#define GEN_SHIFT 2             /* in the carry's flags, which the games hand back */

enum { ON_PAD, ON_SERVER, PLACES };
static const char *const place_name[PLACES] = {"the gamepad", "the server"};
static struct keep {
	char name[CARRY_NAME];          /* whose; "": free */
	uint8_t sram[FILE_BYTES];       /* the generation behind them for the file */
	uint32_t gen;
	bool any;               /* there are some: found, or played */
	bool known;             /* they go on from what was found, or there was nothing */
	bool news;              /* played, and not stored anywhere yet */
	bool played;            /* since the last start of the clock */
	struct {
		bool seen, has;
		uint32_t gen;
		uint64_t at;    /* not before */
		int failed;
	} in[PLACES];
} keeps[CARRY_PLACES];
static uint8_t came[FILE_BYTES + 1];
static int its, place;          /* whose turn it is, and where */
static bool running, sending;
static uint32_t turn;           /* which fetch is ours */

static bool usable(int p) { return settings.ssid[0] && (p == ON_PAD ? files_pad() : settings.server[0] != 0); }

void times_take(void)
{
	for (int g = 0; g < CARRY_PLACES; g++) {
		struct keep *k = &keeps[g];
		carry_whose(g, k->name);
		if (!*k->name) continue;
		const uint32_t flags = carry_at(g)->flags;
		memcpy(k->sram, carry_at(g)->sram, CARRY_BYTES);
		k->known = flags & CARRY_KNOWN;
		k->news = k->played = flags & CARRY_NEW;
		k->any = k->known || k->news;
		k->gen = (flags >> GEN_SHIFT) + k->news;
		if (!k->news) carry_clear(g);   /* else once it is stored: they outlast a crash of the clock, too */
	}
}

static void hand(int g)
{
	const struct keep *k = &keeps[g];
	/* (what wasn't stored yet gets its generation again on the way back) */
	if (*k->name) carry_put(g, k->name, k->sram, (k->known ? CARRY_KNOWN : 0) | (k->news ? CARRY_NEW : 0) | (k->gen - (k->news && k->gen)) << GEN_SHIFT);
}
void times_hand(void) { for (int g = 0; g < CARRY_PLACES; g++) hand(g); }

static int find(const char *name)
{
	for (int g = 0; g < CARRY_PLACES; g++) if (*name && !strcmp(keeps[g].name, name)) return g;
	return -1;
}
static void small(char to[CARRY_NAME], const char *from)
{
	int i = 0;
	for (; i < CARRY_NAME - 1 && from[i]; i++) to[i] = (char)(from[i] >= 'A' && from[i] <= 'Z' ? from[i] + 32 : from[i]);
	to[i] = 0;
}
/* A place for another: a free one, else one with nothing that isn't stored, else the last */
static int room(int not)
{
	int g = -1;

	for (int i = CARRY_PLACES - 1; i >= 0; i--) if (i != not && !*keeps[i].name) return i;
	for (int i = 0; i < CARRY_PLACES; i++) if (i != not && !keeps[i].news) g = i;
	return g >= 0 ? g : not == CARRY_PLACES - 1 ? 0 : CARRY_PLACES - 1;
}
static void leave(int g)
{
	if (running && its == g) {
		if (fetch_turn() == turn) fetch_stop();
		running = false;
	}
	if (keeps[g].news) printf("%s: what it kept is lost, no room for it and nobody to store it\n", keeps[g].name);
	carry_clear(g);
	memset(&keeps[g], 0, sizeof keeps[g]);
}
static void make_room(const char *program, bool sure)
{
	char name[CARRY_NAME];
	int g = -1;

	small(name, program);
	if (!*name || find(name) >= 0) return;
	bool all = !sure;
	for (int i = 0; i < CARRY_PLACES; i++) all &= keeps[i].news;
	if (all) return;                              /* nothing is lost for a guess */
	for (int i = 0; i < CARRY_PLACES; i++) if (!strcmp(name, carry_old[i])) g = i;    /* a build from before looks only there */
	if (g < 0) g = room(-1);
	else if (keeps[g].news) {                     /* another's, not stored yet: out of its way */
		const int to = room(g);
		leave(to);
		keeps[to] = keeps[g];
		hand(to);
		keeps[g].news = false;
	}
	leave(g);
	memcpy(keeps[g].name, name, sizeof name);
}

/* Every place there is was looked at, or can't be now */
static bool looked(const struct keep *k)
{
	for (int p = 0; p < PLACES; p++) if (usable(p) && !k->in[p].seen && !k->in[p].failed) return false;
	return true;
}
void times_want(const char *program) { make_room(program, true); }
void times_likely(const char *program) { make_room(program, false); }

bool times_ready(const char *program)
{
	char name[CARRY_NAME];
	small(name, program);
	const int g = find(name);
	return g < 0 || looked(&keeps[g]);
}

static uint32_t get32(const uint8_t *b) { return b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24; }
static void put32(uint8_t *b, uint32_t v) { for (int i = 0; i < 4; i++) b[i] = (uint8_t)(v >> 8 * i); }

/* What is in a place, against ours */
static void found(struct keep *k, int p, uint32_t gen)
{
	k->in[p].has = true;
	k->in[p].gen = gen;
	if (k->any && !memcmp(k->sram, came, CARRY_BYTES)) {
		if (gen > k->gen) k->gen = gen;
		if (gen == k->gen && k->news) {         /* it was stored, and nobody heard */
			k->news = false;
			carry_clear(its);
		}
	} else if (k->played && k->known) {
		if (gen >= k->gen) k->gen = gen + 1;
	} else if (k->any && k->known && gen <= k->gen && !(gen == k->gen && p == ON_PAD)) {
		if (gen == k->gen) k->gen++;            /* others of the same age: ours go there, too */
	} else {
		/* played with nothing known: what was there is more */
		if (k->news) printf("%s: %s has something already, the new is dropped\n", keeps[its].name, place_name[p]);
		memcpy(k->sram, came, CARRY_BYTES);
		k->gen = gen + (k->any && k->known && gen == k->gen);
		k->any = k->known = true;
		k->news = k->played = false;
		carry_clear(its);
	}
}

static void ended(bool ok)
{
	struct keep *const k = &keeps[its];
	const char *why = ok ? "" : fetch_error();
	const uint32_t size = fetch_size();
	const int p = place;

	fetch_stop();
	k->in[p].at = time_us_64() + (k->in[p].failed < 3 ? AGAIN_US : SELDOM_US);
	if (ok && sending) {
		k->in[p].has = true;
		k->in[p].gen = k->gen;
		k->in[p].failed = 0;
		k->news = false;
		carry_clear(its);
		printf("%s: stored on %s\n", keeps[its].name, place_name[p]);
	} else if (!sending && (ok || strstr(why, "404") || strstr(why, "too large"))) {
		k->in[p].seen = true;
		k->in[p].failed = 0;
		k->in[p].at = 0;
		if (ok && (size == CARRY_BYTES || size == FILE_BYTES)) found(k, p, size == FILE_BYTES ? get32(came + CARRY_BYTES) : 0);
	} else if (!k->in[p].failed++) printf("%s: on %s: %s\n", keeps[its].name, place_name[p], why);
	if (!k->known && looked(k)) {                   /* nothing found, and somebody was asked */
		for (int q = 0; q < PLACES; q++) if (k->in[q].seen) k->known = true;
	}
}

void times_poll(void)
{
	char u[96];

	if (running) {
		if (fetch_turn() != turn) { running = false; return; }    /* a scene took it: again when that is done */
		const enum fetch_state s = fetch_poll();
		if (s == FETCH_BUSY) return;
		running = false;
		ended(s == FETCH_DONE);
		return;
	}
	if (++place == PLACES) { place = 0; its = (its + 1) % CARRY_PLACES; }
	struct keep *const k = &keeps[its];
	if (!*k->name || !usable(place) || time_us_64() < k->in[place].at) return;
	sending = k->in[place].seen;    /* first ask: nobody's records are written over unseen */
	if (sending && (!k->known || !k->any || !looked(k) || (k->in[place].has && k->in[place].gen >= k->gen))) return;
	if (strcmp(timesync_state(), "CONNECTED") || fetch_poll() != FETCH_IDLE) return;
	if (place == ON_PAD) snprintf(u, sizeof u, FILES_PAD_URL "state/%s", keeps[its].name);
	else snprintf(u, sizeof u, "http://%s/state/%s", settings.server, keeps[its].name);
	put32(k->sram + CARRY_BYTES, k->gen);
	if (sending) fetch_put(u, k->sram, FILE_BYTES);
	else fetch_start(u, came, FILE_BYTES);
	running = true;
	turn = fetch_turn();
}
