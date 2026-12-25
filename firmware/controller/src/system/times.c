/* The cartridges' memories between the server and the games, see times.h */
#include "times.h"

#include <stdio.h>
#include <string.h>

#include "fetch.h"
#include "pico/stdlib.h"
#include "settings.h"
#include "timesync.h"

#define AGAIN_US 5000000
#define SELDOM_US 30000000      /* after three tries */

static const char *const name[CARRY_GAMES] = {"kart", "fzero", "mworld"};
static struct keep {
	uint8_t sram[CARRY_BYTES];
	bool known;             /* they are the server's, or go on from them */
	bool news;              /* not yet there */
	uint64_t at;            /* not before */
	int failed;
} keeps[CARRY_GAMES];
static uint8_t came[CARRY_BYTES + 1];
static int its;                 /* whose turn it is */
static bool running, sending;
static uint32_t turn;           /* which fetch is ours */

void times_take(void)
{
	for (int g = 0; g < CARRY_GAMES; g++) {
		struct keep *k = &keeps[g];
		if (!carry_good(g)) continue;
		memcpy(k->sram, carry_at(g)->sram, sizeof k->sram);
		k->known = carry_at(g)->flags & CARRY_KNOWN;
		k->news = carry_at(g)->flags & CARRY_NEW;
		if (!k->news) carry_clear(g);   /* else once the server has them: they outlast a crash of the clock, too */
	}
}

void times_hand(void)
{
	for (int g = 0; g < CARRY_GAMES; g++) carry_put(g, keeps[g].sram, (keeps[g].known ? CARRY_KNOWN : 0) | (keeps[g].news ? CARRY_NEW : 0));
}

bool times_ready(int game) { return keeps[game].known || keeps[game].failed || !settings.server[0] || !settings.ssid[0]; }

static void ended(bool ok)
{
	struct keep *const k = &keeps[its];
	const char *why = ok ? "" : fetch_error();
	const uint32_t size = fetch_size();

	fetch_stop();
	k->at = time_us_64() + (k->failed < 3 ? AGAIN_US : SELDOM_US);
	if (ok && sending) {
		k->news = false;
		k->failed = 0;
		carry_clear(its);
		printf("%s: its records are stored on the server\n", name[its]);
	} else if (ok || strstr(why, "404") || strstr(why, "too large")) {
		if (sending) goto bad;
		if (ok && size == CARRY_BYTES) {
			/* played without them meanwhile: the older ones are more */
			if (k->news) printf("%s: the server has records already, the new ones are dropped\n", name[its]);
			memcpy(k->sram, came, sizeof k->sram);
			k->news = false;
			carry_clear(its);
		} else if (!k->news) memset(k->sram, 0, sizeof k->sram);
		k->known = true;
		k->failed = 0;
		k->at = 0;
	} else {
bad:
		if (!k->failed++) printf("%s: its records: %s\n", name[its], why);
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
	its = (its + 1) % CARRY_GAMES;
	struct keep *const k = &keeps[its];
	if ((k->known && !k->news) || !settings.server[0] || time_us_64() < k->at) return;
	if (strcmp(timesync_state(), "CONNECTED") || fetch_poll() != FETCH_IDLE) return;
	snprintf(u, sizeof u, "http://%s/state/%s", settings.server, name[its]);
	sending = k->known;         /* first ask: nobody's records are written over unseen */
	if (sending) fetch_put(u, k->sram, sizeof k->sram);
	else fetch_start(u, came, sizeof came - 1);
	running = true;
	turn = fetch_turn();
}
