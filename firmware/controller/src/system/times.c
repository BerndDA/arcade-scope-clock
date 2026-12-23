/* Mario Kart's best times between the server and Kart, see times.h */
#include "times.h"

#include <stdio.h>
#include <string.h>

#include "carry.h"
#include "fetch.h"
#include "pico/stdlib.h"
#include "settings.h"
#include "timesync.h"

#define AGAIN_US 5000000
#define SELDOM_US 30000000      /* after three tries */

static uint8_t sram[CARRY_BYTES], came[CARRY_BYTES + 1];
static bool known;              /* they are the server's, or go on from them */
static bool news;               /* not yet there */
static bool running, sending;
static uint32_t turn;           /* which fetch is ours */
static uint64_t at;             /* not before */
static int failed;

void times_take(void)
{
	if (!carry_good()) return;
	memcpy(sram, carry_at()->sram, sizeof sram);
	known = carry_at()->flags & CARRY_KNOWN;
	news = carry_at()->flags & CARRY_NEW;
	if (!news) carry_clear();   /* else once the server has them: they outlast a crash of the clock, too */
}

void times_hand(void) { carry_put(sram, (known ? CARRY_KNOWN : 0) | (news ? CARRY_NEW : 0)); }

bool times_ready(void) { return known || failed || !settings.server[0] || !settings.ssid[0]; }

static void ended(bool ok)
{
	const char *why = ok ? "" : fetch_error();
	const uint32_t size = fetch_size();

	fetch_stop();
	at = time_us_64() + (failed < 3 ? AGAIN_US : SELDOM_US);
	if (ok && sending) {
		news = false;
		failed = 0;
		carry_clear();
		printf("kart: best times stored on the server\n");
	} else if (ok || strstr(why, "404") || strstr(why, "too large")) {
		if (sending) goto bad;
		if (ok && size == CARRY_BYTES) {
			/* played without them meanwhile: the older ones are more */
			if (news) printf("kart: the server has best times already, the new ones are dropped\n");
			memcpy(sram, came, sizeof sram);
			news = false;
			carry_clear();
		} else if (!news) memset(sram, 0, sizeof sram);
		known = true;
		failed = 0;
		at = 0;
	} else {
bad:
		if (!failed++) printf("kart: best times: %s\n", why);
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
	if ((known && !news) || !settings.server[0] || time_us_64() < at) return;
	if (strcmp(timesync_state(), "CONNECTED") || fetch_poll() != FETCH_IDLE) return;
	snprintf(u, sizeof u, "http://%s/state/kart", settings.server);
	sending = known;            /* first ask: nobody's times are written over unseen */
	if (sending) fetch_put(u, sram, sizeof sram);
	else fetch_start(u, came, sizeof came - 1);
	running = true;
	turn = fetch_turn();
}
