/* See sidkick_server.h */
#include "sidkick_server.h"

#include <stdio.h>
#include <string.h>

#include "crc32.h"
#include "fetch.h"
#include "pico/stdlib.h"
#include "remote.h"
#include "settings.h"
#include "sidkick.h"
#include "sload.h"
#include "timesync.h"

#define KIND "sidkick"
#define SECTORS ((SLOAD_AT_LOADER - SLOAD_AT_SNES) / SLOAD_SECTOR)
#define RING (8u * SLOAD_SECTOR)
#define TEXT 256u                       /* the list: one file */
#define ONCE 64                         /* sums in an answer, as many as sidkick.c keeps */
#define STAY_US 8000u
#define FETCHES 6                       /* for the file */
#define WIFI_US 40000000u               /* so long for the Wi-Fi: it may be that the clock has just started */
#define LISTS 3                         /* and the list so often: the first time it is sometimes not through yet */
#define AWAKE_US 3000000u               /* while the server is slow the updater hears something: after SLOAD_IDLE_US it would go */

static uint8_t *ring, *first, *blank;
static char *text;
static uint32_t *want;                  /* each sector's crc32, as it shall be; behind the file: empty */
static uint32_t size, crc, start, sum;
static int at, many, breaks_off, todo;   /* sectors: the one in work, the file's, which differ; the network */
static uint8_t differs[SECTORS];
static bool second, flowing;            /* compared after writing; the file is on its way */
static uint32_t spoke;

static enum step { WIFI, LIST, LOOKS, CALLED, COMPARES, OPENS, WRITES, LAST, CLOSES, LEAVES, OVER } step;

static void ask(uint8_t command, const void *head, uint32_t k, const uint8_t *data, uint32_t len)
{
	spoke = time_us_32();
	sidkick_ask(command, head, k, data, len);
}
static void failed(const char *why) { step = OVER; sidkick_fails(why); }

static void flow(void)
{
	char url[96];
	snprintf(url, sizeof url, "http://%s/" KIND "/%08lx", settings.server, (unsigned long)crc);
	fetch_stream(url, ring, RING);
	flowing = true;
}
/* Sector s has come; the ones before it aren't needed any more. NULL: not yet, or all has failed */
static const uint8_t *sector(int s)
{
	static int given;

	if (!flowing) { given = 0; flow(); }
	for (;;) {
		const enum fetch_state f = fetch_poll();
		if (fetch_size() && fetch_size() != size) { failed("WRONG FILE ON SERVER"); return NULL; }
		if (given < s && fetch_got() >= (uint32_t)(given + 1) * SLOAD_SECTOR) { fetch_used(SLOAD_SECTOR); given++; continue; }
		if (given == s && fetch_got() >= (uint32_t)(s + 1) * SLOAD_SECTOR) return ring + (uint32_t)s * SLOAD_SECTOR % RING;
		if (f == FETCH_BUSY) return NULL;
		printf("sidkick: %s%s\n", fetch_error(), breaks_off + 1 < FETCHES ? ", once more" : "");
		if (++breaks_off == FETCHES) { failed("THE SERVER IS GONE"); return NULL; }
		given = 0;
		flow();
		return NULL;
	}
}

static void get_list(void)
{
	char url[96];
	snprintf(url, sizeof url, "http://%s/" KIND ".txt", settings.server);
	fetch_start(url, (uint8_t *)text, TEXT - 1);
	step = LIST;
}
static bool wifi(void)
{
	const char *const w = timesync_state();

	if (!strcmp(w, "CONNECTED")) {
		sidkick_sends(0, "");
		get_list();
		return true;
	}
	if (!strcmp(w, "OFF") || !strcmp(w, "NO CHIP") || time_us_32() - spoke > WIFI_US) failed("NO WI-FI");
	return false;
}

static void listed(void)
{
	const enum fetch_state f = fetch_poll();
	const char *p = text;
	struct remote_line l;

	if (f == FETCH_BUSY) return;
	if (f != FETCH_DONE) {
		const bool none = !strcmp(fetch_error(), "the server answered 404");
		const bool more = !none && ++breaks_off < LISTS;
		printf("sidkick: %s%s\n", fetch_error(), more ? ", once more" : "");
		if (more) get_list();
		else failed(none ? "NONE ON THE SERVER" : "NO SERVER");
		return;
	}
	text[fetch_size()] = 0;
	if (!remote_index(&p) || !remote_next(&p, &l) || l.size % SLOAD_SECTOR || l.size < SLOAD_SECTOR || l.size > SECTORS * SLOAD_SECTOR) {
		failed("WRONG FILE ON SERVER");
		return;
	}
	size = l.size;
	crc = l.crc;
	many = (int)(size / SLOAD_SECTOR);
	at = breaks_off = 0;
	sum = 0;
	flowing = false;
	step = LOOKS;
}

/* The first time: what each sector shall be */
static bool looks(void)
{
	const uint8_t *const d = sector(at);

	if (!d) return false;
	if (!at) memcpy(first, d, SLOAD_SECTOR);
	want[at] = crc32(d, SLOAD_SECTOR);
	sum = crc32_on(sum, d, SLOAD_SECTOR);
	if (++at < many) return true;
	fetch_stop();
	start = first[4] | (uint32_t)first[5] << 8 | (uint32_t)first[6] << 16 | (uint32_t)first[7] << 24;
	if (sum != crc || !(start & 1) || start < SLOAD_XIP + SLOAD_AT_SNES || start >= SLOAD_XIP + SLOAD_AT_SNES + size) {
		failed("WRONG FILE ON SERVER");
		return false;
	}
	memset(blank, 0xFF, SLOAD_SECTOR);
	const uint32_t empty = crc32(blank, SLOAD_SECTOR);
	for (int i = many; i < (int)SECTORS; i++) want[i] = empty;
	step = CALLED;
	sidkick_calls();
	return false;
}

static void sums(void)
{
	const uint32_t from = SLOAD_AT_SNES / SLOAD_SECTOR + (uint32_t)at;
	const int k = (int)SECTORS - at < ONCE ? (int)SECTORS - at : ONCE;

	ask(SLOAD_SUMS, (const uint8_t[4]){ (uint8_t)from, (uint8_t)(from >> 8), (uint8_t)k, 0 }, 4, NULL, 0);
}
static void compare(void)
{
	at = todo = 0;
	step = COMPARES;
	sums();
}
static void leave(void)
{
	printf("sidkick: %s\n", second ? "written and compared" : "it has that already: nothing written");
	step = LEAVES;                  /* (answered, the phase is DONE, and this here isn't called any more) */
	ask(SLOAD_LEAVE, NULL, 0, NULL, 0);
}
static void compared(void)
{
	uint32_t k;
	const uint8_t *const a = sidkick_answer(&k);

	if (!k || k % 4 || at + (int)(k / 4) > (int)SECTORS) { failed("A STRANGE ANSWER"); return; }
	for (uint32_t i = 0; i < k; i += 4, at++) todo += differs[at] = (a[i] | (uint32_t)a[i + 1] << 8 | (uint32_t)a[i + 2] << 16 | (uint32_t)a[i + 3] << 24) != want[at];
	if (at < (int)SECTORS) { sums(); return; }
	if (second) {
		if (todo) { failed("IT ISN'T AS SENT"); return; }
		step = CLOSES;
		ask(SLOAD_CLOSE, (const uint8_t[5]){ SLOAD_SNES, first[4], first[5], first[6], first[7] }, 5, NULL, 0);
		return;
	}
	if (!todo && sidkick_info()->whole >> SLOAD_SNES & 1 && sidkick_info()->start[SLOAD_SNES] == start) { leave(); return; }
	printf("sidkick: %d sectors to write, %d KB\n", todo, 4 * todo);
	sidkick_sends(todo, "OURS");
	step = OPENS;
	ask(SLOAD_OPEN, (const uint8_t[1]){ SLOAD_SNES }, 1, NULL, 0);
}

static void writes(int s, const uint8_t *d)
{
	const uint32_t to = SLOAD_AT_SNES + (uint32_t)s * SLOAD_SECTOR;
	ask(SLOAD_WRITE, (const uint8_t[4]){ (uint8_t)to, (uint8_t)(to >> 8), (uint8_t)(to >> 16), 0 }, 4, d, SLOAD_SECTOR);
}
/* The next one that differs, but the first */
static bool write_next(void)
{
	while (at < (int)SECTORS && !differs[at]) at++;
	if (at == (int)SECTORS) {
		fetch_stop();
		step = LAST;
		if (differs[0]) writes(0, first);
		return true;
	}
	const uint8_t *const d = at < many ? sector(at) : blank;
	if (step == OVER) return false;
	if (!d) {
		if (time_us_32() - spoke > AWAKE_US) ask(SLOAD_INFO, NULL, 0, NULL, 0);
		return false;
	}
	if (crc32(d, SLOAD_SECTOR) != want[at]) { failed("WRONG FILE ON SERVER"); return false; }
	writes(at++, d);         /* (it stays in the ring until the next is wanted) */
	return true;
}

static bool go(void)            /* false: there is nothing more to do now */
{
	if (step > CALLED && !sidkick_told()) {
		if (sidkick_look()->phase == SIDKICK_FAILED) step = OVER;
		return false;
	}
	switch (step) {
	case WIFI: return wifi();
	case LIST: listed(); return step == LOOKS;
	case LOOKS: return looks();
	case CALLED:
		if (sidkick_look()->phase != SIDKICK_READY) return false;
		second = false;
		compare();
		return true;
	case COMPARES: compared(); return true;
	case OPENS:
		at = 1;
		breaks_off = 0;
		flowing = false;
		step = WRITES;
		return true;
	case WRITES: return write_next();
	case LAST:
		second = true;
		compare();
		return true;
	case CLOSES: leave(); return true;
	default: return false;
	}
}

void sidkick_server_poll(void)
{
	const uint32_t from = time_us_32();
	while (go() && time_us_32() - from < STAY_US) {}
}

bool sidkick_server_enter(uint8_t *ram, size_t room)
{
	if (!settings.server[0]) { printf("sidkick: failed, no server (@server)\n"); return false; }
	if (room < RING + 2 * SLOAD_SECTOR + TEXT + SECTORS * sizeof *want) { printf("sidkick: failed, no memory\n"); return false; }
	if (!sidkick_enter_self()) return false;
	ring = ram;
	first = ring + RING;
	blank = first + SLOAD_SECTOR;
	want = (uint32_t *)(void *)(blank + SLOAD_SECTOR);
	text = (char *)(want + SECTORS);
	step = WIFI;
	breaks_off = 0;
	spoke = time_us_32();
	sidkick_sends(0, "WAITING FOR WI-FI");
	return true;
}
