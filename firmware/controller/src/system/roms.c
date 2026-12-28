/* The games from the server, see roms.h */
#include "roms.h"

#include <stdio.h>
#include <string.h>

#include "crc32.h"
#include "fetch.h"
#include "files.h"
#include "pico/stdlib.h"
#include "radio.h"
#include "remote.h"
#include "timesync.h"

#define RETRY_US 5000000
#define IDLE_RETRY_US 30000000   /* nobody waits for it */

static const char *const prefix[ROM_KINDS] = {"c64/", "vectrex/", "gameboy/", "firmware/"};

static struct { uint32_t crc, size : 24, kind : 8; char name[ROMS_NAME]; } list[ROMS_MAX];
static char text[ROMS_MAX * 56 + 256];   /* the list on its way */
static int count;
static bool known, old = true;          /* old: to be fetched */
static bool lost;                       /* the last try failed */
static bool listing;
static bool radio_next, radio_now, radio_asked;   /* the radio's stations: to be fetched after the list; on their way; roms.h */
static uint64_t list_at;                /* not before */
static uint32_t turn;                   /* which fetch is ours: another may take it from us */
static int chosen[ROM_KINDS];

/* The file for the scene */
static enum { OFF, LIST, FILE_COMES, READY, FAILED } state;
static struct { enum rom_kind kind; const char *name; int i; uint8_t *to; uint32_t max; bool at_end; } want;
static int getting;                     /* in list[] */
static uint8_t *at;
static uint32_t size;
static uint64_t retry_at;
static char error[48];

/* ---- the list */

static int find(enum rom_kind k, int i)
{
	for (int n = 0; n < count; n++)
		if (list[n].kind == k && !i--) return n;
	return -1;
}

static int find_name(enum rom_kind k, const char *name)
{
	for (int i = 0, n; (n = find(k, i)) >= 0; i++)
		if (!strcmp(list[n].name, name)) return i;
	return -1;
}

/* A program's line goes on with its SHA-256, for the boot loader, and its title: kept as "JACK", 0, "JACK IN THE DARK" */
static void program(char *name, const char *s, int len)
{
	const char *const sum = memchr(s, ' ', (size_t)len), *const title = sum ? memchr(sum + 1, ' ', (size_t)(len - (sum + 1 - s))) : NULL;
	const int n = sum ? (int)(sum - s) : len;

	if (n >= ROMS_NAME - 1) return;              /* (none has so long a name) */
	name[n] = name[n + 1] = 0;
	if (title) snprintf(name + n + 1, (size_t)(ROMS_NAME - 1 - n), "%.*s", len - (int)(title + 1 - s), title + 1);
}

static bool read_list(void)
{
	char was[ROM_KINDS][ROMS_NAME];
	struct remote_line l;
	const char *p = text;

	if (!remote_index(&p)) return false;
	for (int k = 0; k < ROM_KINDS; k++) snprintf(was[k], ROMS_NAME, "%s", roms_name(k, chosen[k]));
	count = 0;
	while (remote_next(&p, &l)) {
		for (int k = 0; k < ROM_KINDS && count < ROMS_MAX; k++) {
			const int n = (int)strlen(prefix[k]);
			if (l.len <= n || strncmp(l.name, prefix[k], (size_t)n) || l.size >= 1u << 24) continue;
			list[count].crc = l.crc;
			list[count].size = l.size & 0xFFFFFF;
			list[count].kind = (uint8_t)k;
			char *const name = list[count++].name;
			snprintf(name, ROMS_NAME, "%.*s", l.len - n, l.name + n);
			if (k == ROM_FIRMWARE) program(name, l.name + n, l.len - n);
			break;
		}
	}
	for (int k = 0; k < ROM_KINDS; k++) {   /* the menu's choice stays, wherever it is now */
		const int i = find_name(k, was[k]);
		chosen[k] = i < 0 ? 0 : i;
	}
	return true;
}

static void fail(const char *why)
{
	snprintf(error, sizeof error, "%s", why);
	printf("games: %s: %s\n", files_name(), why);
	retry_at = time_us_64() + RETRY_US;
	old = true;                          /* a file that isn't there: the list may have changed */
	state = FAILED;
}

void roms_poll(void)
{
	if (listing) {
		if (fetch_turn() != turn) {      /* somebody took it: again later */
			listing = false;
			return;
		}
		const enum fetch_state s = fetch_poll();
		if (s == FETCH_BUSY) return;
		listing = false;
		if (radio_now) {
			radio_next = false;
			radio_asked = true;
			if (s == FETCH_DONE) {
				text[fetch_size()] = 0;
				radio_stations(text);
			} else if (strcmp(fetch_error(), "the server answered 404")) printf("radio: the stations: %s\n", fetch_error());
			fetch_stop();
			return;
		}
		if (s == FETCH_DONE) text[fetch_size()] = 0;
		const bool ok = s == FETCH_DONE && read_list();
		lost = !ok;
		const char *why = s == FETCH_DONE ? "no list of games there" : fetch_error();
		if (ok) {
			if (!known) printf("games: %d from %s\n", count, files_name());
			known = true;
			old = false;
			radio_next = true;
		} else {
			radio_asked = true;
			list_at = time_us_64() + (state == OFF ? IDLE_RETRY_US : RETRY_US);
			if (state == LIST) fail(why);
		}
		fetch_stop();
		return;
	}
	if (files_pad_new()) roms_look_again();   /* its card's games instead */
	if (!(old && time_us_64() >= list_at) && !radio_next) return;
	if (!files_any() || strcmp(timesync_state(), "CONNECTED") || fetch_poll() != FETCH_IDLE) return;
	listing = true;
	radio_now = !(old && time_us_64() >= list_at);
	fetch_start(radio_now ? FILES_URL "radio.txt" : FILES_URL "games.txt", (uint8_t *)text, sizeof text - 1);
	turn = fetch_turn();
}

void roms_look_again(void)
{
	old = true;
	list_at = 0;
}

void roms_forget(void)
{
	if (listing && fetch_turn() == turn) fetch_stop();
	listing = known = radio_next = radio_asked = false;
	count = 0;
	roms_look_again();
}

bool roms_program(const char *name, uint32_t *size_is, uint32_t *crc)
{
	const int i = find_name(ROM_FIRMWARE, name), n = i < 0 ? -1 : find(ROM_FIRMWARE, i);
	if (n < 0) return false;
	*size_is = list[n].size;
	*crc = list[n].crc;
	return true;
}
const char *roms_title(const char *name)
{
	const int i = find_name(ROM_FIRMWARE, name), n = i < 0 ? -1 : find(ROM_FIRMWARE, i);
	return n < 0 ? "" : list[n].name + strlen(list[n].name) + 1;
}
bool roms_firmware(const char *name)
{
	uint32_t n, c;
	return roms_program(name, &n, &c);
}

bool roms_known(void) { return known; }
bool roms_radio_asked(void) { return radio_asked; }
bool roms_reached(void) { return known && !lost && !strcmp(timesync_state(), "CONNECTED"); }

int roms_count(enum rom_kind k)
{
	int n = 0;
	for (int i = 0; i < count; i++) n += list[i].kind == k;
	return n;
}

const char *roms_name(enum rom_kind k, int i)
{
	const int n = i < 0 ? -1 : find(k, i);
	return n < 0 ? "" : list[n].name;
}

bool roms_there(enum rom_kind k, const char *name) { return find_name(k, name) >= 0; }

int roms_chosen(enum rom_kind k) { return chosen[k]; }

void roms_choose(enum rom_kind k, int i)
{
	if (i >= 0 && i < roms_count(k)) chosen[k] = i;
}

void roms_step(enum rom_kind k, int dir)
{
	const int n = roms_count(k);
	if (n) chosen[k] = ((chosen[k] + dir) % n + n) % n;
}

const char *roms_label(enum rom_kind k)
{
	if (roms_count(k)) return roms_name(k, chosen[k]);
	return !files_any() ? "NO SERVER" : known ? "NONE" : "NOT LOADED";
}

/* ---- the file */

void roms_load(enum rom_kind k, const char *name, int i, uint8_t *to, uint32_t max, bool at_end)
{
	roms_stop();
	want.kind = k;
	want.name = name;
	want.i = i;
	want.to = to;
	want.max = max;
	want.at_end = at_end;
	if (old) list_at = 0;
	state = LIST;
}

static void get(void)
{
	char url[96];
	const int n = find(want.kind, want.name ? find_name(want.kind, want.name) : want.i);

	if (n < 0) {
		fail("NOT ON THE SERVER");
		return;
	}
	if (list[n].size > want.max) {
		fail("TOO LARGE FOR THE CLOCK");
		return;
	}
	getting = n;
	size = list[n].size;
	at = want.to + (want.at_end ? (want.max - size) & ~7u : 0);
	snprintf(url, sizeof url, FILES_URL "games/%08lx", (unsigned long)list[n].crc);
	fetch_start(url, at, size);
	turn = fetch_turn();
	state = FILE_COMES;
}

bool roms_loaded(void)
{
	switch (state) {
	case LIST:
		if (known && !old && !listing) get();
		return false;
	case FILE_COMES: {
		if (fetch_turn() != turn) {
			state = LIST;
			return false;
		}
		const enum fetch_state s = fetch_poll();
		if (s == FETCH_BUSY) return false;
		const bool whole = s == FETCH_DONE && fetch_size() == size && crc32(at, size) == list[getting].crc;
		if (whole) state = READY;
		else fail(s == FETCH_DONE ? "a damaged file" : fetch_error());
		fetch_stop();
		return whole;
	}
	case FAILED:
		if (time_us_64() >= retry_at) state = LIST;
		return false;
	default:
		return false;
	}
}

const uint8_t *roms_file(uint32_t *n)
{
	*n = state == READY ? size : 0;
	return state == READY ? at : NULL;
}

void roms_stop(void)
{
	if (state == FILE_COMES && fetch_turn() == turn) fetch_stop();   /* it writes into the shared RAM */
	state = OFF;
}

void roms_hint(char *s, size_t n)
{
	if (state == FAILED && files_any()) snprintf(s, n, "%s", error);
	else if (state == READY) snprintf(s, n, "IT DOESN'T RUN");
	else remote_waits(s, n);
}
