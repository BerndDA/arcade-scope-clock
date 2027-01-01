/* See fill.h */
#include "fill.h"

#include <stdio.h>
#include <string.h>

#include "crc32.h"
#include "fetch.h"
#include "files.h"
#include "keep.h"
#include "pico/stdlib.h"
#include "remote.h"
#include "settings.h"
#include "sfile.h"
#include "sid_bus.h"
#include "sound.h"
#include "stick.h"

#define LISTS "lists"
#define LISTS_ROOM 8192u                /* lists.txt: 135 lists with all of HVSC take 3.5 KB */
#define LIST_ROOM 48000u                /* the longest list: 1,024 files */
#define RING (12u * SFILE_BYTES)        /* a part never goes round its end */
#define STAY_US 12000u
#define START_US 4000000u
#define SHOW_US 6000000u
#define TRIES 4                         /* for a file from the server */

static struct fill_view v;
static uint32_t since, began;
static uint8_t *stick_ram, *ring;
static char *lists, *theirs, *list, *old;       /* lists.txt here and there; a list here, and there */
static const char *at;                  /* in lists */
static struct remote_line kind;         /* the list in work */
static uint32_t list_size;
static uint32_t *olds;                  /* in old: the crc32s in the stick's list */
static int nold, away;
static const char *file_at;             /* in list */
static struct remote_line file;
static uint64_t bytes;

static enum step { START, LISTS_HERE, LISTS_THERE, NEXT_LIST, LIST_THERE, LIST_HERE, NEXT_FILE, FILE_GOES, LIST_GOES, AWAY, LISTS_GO } step;

/* ---- A file on its way to the stick: from RAM, or from the server by the ring */
static struct { char name[SFILE_NAME + 1]; const uint8_t *ram; uint32_t size, crc, sent, part; bool asked, whole; int tries; char url[96]; } out;

static void fail(const char *why)
{
	fetch_stop();
	stick_stop();
	snprintf(v.error, sizeof v.error, "%s", why);
	printf("fill: failed, %s%s%s\n", *v.kind ? v.kind : "", *v.kind ? ": " : "", why);
	v.phase = FILL_FAILED;
	since = time_us_32();
}

static void again(void)
{
	stick_stop();
	out.sent = out.part = 0;
	out.asked = out.whole = false;
	if (!out.ram) fetch_stream(out.url, ring, RING);
}
/* ram NULL: path from the server */
static void send(const char *path, const uint8_t *ram, uint32_t size, uint32_t crc)
{
	snprintf(out.name, sizeof out.name, SFILE_FOLDER "%s", path);
	snprintf(out.url, sizeof out.url, "http://%s/%s", settings.server, path);
	out.ram = ram;
	out.size = size;
	out.crc = crc;
	out.tries = 0;
	again();
}

/* True: it is there. Else it is still on its way, or all has failed */
static bool sends(void)
{
	static uint8_t crc[4];          /* stays until it has gone over */

	if (!out.ram && !out.whole) {
		const enum fetch_state f = fetch_poll();
		if (f == FETCH_FAILED || (fetch_size() && fetch_size() != out.size)) {
			if (f == FETCH_FAILED && ++out.tries < TRIES) { printf("fill: %s: %s, once more\n", out.name, fetch_error()); v.done -= out.sent; again(); }
			else fail(f == FETCH_FAILED ? fetch_error() : "another size than in the list");
			return false;
		}
	}
	if (out.asked) {
		const enum stick_state s = stick_poll();
		if (s == STICK_BUSY) return false;
		if (s != STICK_DONE) { fail(stick_error()); return false; }
		out.asked = false;
		if (out.whole) return true;
		if (!out.ram) fetch_used(out.part);
		out.sent += out.part;
		v.done += out.ram ? 0 : out.part;
	}
	if (out.sent < out.size) {
		const uint32_t n = out.size - out.sent < SFILE_BYTES ? out.size - out.sent : SFILE_BYTES;
		if (!out.ram && fetch_got() < out.sent + n) return false;
		out.part = n;
		stick_fill(SFILE_PART, out.name, out.sent, out.ram ? out.ram + out.sent : ring + out.sent % RING, n, out.size);
	} else {
		if (!out.ram) fetch_stop();
		out.whole = true;
		sfile_put(crc, out.crc);
		stick_fill(SFILE_WHOLE, out.name, 0, crc, 4, out.size);
	}
	out.asked = true;
	return false;
}

/* ---- Lists */
static void from_server(const char *name, char *to, uint32_t room)
{
	char url[96];
	snprintf(url, sizeof url, "http://%s/%s.txt", settings.server, name);
	fetch_start(url, (uint8_t *)to, room - 1);
}
static bool server_has(char *to)        /* it is here, with an end */
{
	const enum fetch_state s = fetch_poll();
	if (s == FETCH_FAILED) fail(fetch_error());
	if (s != FETCH_DONE) return false;
	to[fetch_size()] = 0;
	return true;
}
static void from_stick(const char *name, char *to, uint32_t room)
{
	char path[SFILE_NAME + 1];
	snprintf(path, sizeof path, SFILE_FOLDER "%s.txt", name);
	stick_get(path, (uint8_t *)to, room - 1);
}
static bool stick_has(char *to)         /* the same; nothing, if it isn't there */
{
	const enum stick_state s = stick_poll();
	if (s == STICK_BUSY) return false;
	if (s == STICK_DONE) { to[stick_size()] = 0; return true; }
	if (!stick_has_not()) { fail(stick_error()); return false; }
	*to = 0;
	return true;
}

static bool is_kind(const struct remote_line *l)
{
	if (l->len < 1 || l->len > 12) return false;
	for (int i = 0; i < l->len; i++) if (l->name[i] < 'a' || l->name[i] > 'z') return false;
	return true;
}
/* Does the stick's lists.txt name this one? */
static bool there_already(const struct remote_line *k)
{
	const char *p = theirs;
	struct remote_line l;

	if (!remote_index(&p)) return false;
	while (remote_next(&p, &l)) if (l.crc == k->crc && l.size == k->size && l.len == k->len && !memcmp(l.name, k->name, (size_t)l.len)) return true;
	return false;
}
/* The crc32s of a list over the list itself: a line is longer than four bytes */
static int crcs(char *text, uint32_t *to)
{
	const char *p = text;
	struct remote_line l;
	int n = 0;

	if (remote_index(&p)) while (remote_next(&p, &l)) to[n++] = l.crc;
	return n;
}
static bool among(const uint32_t *c, int n, uint32_t crc)
{
	for (int i = 0; i < n; i++) if (c[i] == crc) return true;
	return false;
}

static void finished(void)
{
	const uint32_t ms = (time_us_32() - began) / 1000;
	printf("fill: done, %d files, %lu KB in %lu s\n", v.all, (unsigned long)(bytes / 1024), (unsigned long)(ms / 1000));
	v.phase = FILL_DONE;
	since = time_us_32();
}

static void next_list(void)
{
	do {
		if (!remote_next(&at, &kind)) {
			*v.kind = 0;
			if (!strcmp(lists, theirs)) { finished(); return; }
			send(LISTS ".txt", (const uint8_t *)lists, (uint32_t)strlen(lists), crc32(lists, strlen(lists)));
			step = LISTS_GO;
			return;
		}
	} while (!is_kind(&kind) || there_already(&kind));
	snprintf(v.kind, sizeof v.kind, "%.*s", kind.len, kind.name);
	v.phase = FILL_COMPARES;
	from_stick(v.kind, old, LIST_ROOM);
	step = LIST_THERE;
}

/* What is new in it */
static void compare(void)
{
	const char *p = list;
	struct remote_line l;

	nold = crcs(old, olds);
	v.file = v.files = 0;
	v.done = v.total = 0;
	if (remote_index(&p)) {
		file_at = p;
		while (remote_next(&p, &l)) if (!among(olds, nold, l.crc)) { v.files++; v.total += l.size; }
	} else file_at = "";            /* no files belong to it: the radio's stations */
	printf("fill: %s: %d new files, %lu KB\n", v.kind, v.files, (unsigned long)(v.total / 1024));
	step = NEXT_FILE;
}

static void next_file(void)
{
	char path[32];

	while (remote_next(&file_at, &file)) {
		if (among(olds, nold, file.crc)) continue;
		v.phase = FILL_COPIES;
		v.file++;
		snprintf(path, sizeof path, "%s/%08lx", v.kind, (unsigned long)file.crc);
		send(path, NULL, file.size, file.crc);
		step = FILE_GOES;
		return;
	}
	snprintf(path, sizeof path, "%s.txt", v.kind);
	send(path, (const uint8_t *)list, list_size, kind.crc);
	step = LIST_GOES;
}

/* Away with what only the old list had. First: list becomes its crc32s */
static void next_away(void)
{
	static const uint8_t any[1];
	static int nnew;
	char path[SFILE_NAME + 1];

	if (away < 0) { nnew = crcs(list, (uint32_t *)(void *)list); away = 0; }
	while (away < nold && among((const uint32_t *)(const void *)list, nnew, olds[away])) away++;
	if (away == nold) { step = NEXT_LIST; return; }
	snprintf(path, sizeof path, SFILE_FOLDER "%s/%08lx", v.kind, (unsigned long)olds[away++]);
	stick_fill(SFILE_AWAY, path, 0, any, 1, 0);
	step = AWAY;
}

static void go(void)
{
	struct sback b;

	switch (step) {
	case START:
		if (time_us_32() - since > START_US) { fail("the SIDKick doesn't start"); return; }
		if (!sid_bus_up() || !sid_bus_back(&b)) return;
		if (!b.fills) { fail("the SIDKick's firmware is too old"); return; }
		v.phase = FILL_COMPARES;
		from_server(LISTS, lists, LISTS_ROOM);
		step = LISTS_HERE;
		return;
	case LISTS_HERE:
		if (!server_has(lists)) return;
		at = lists;
		if (!remote_index(&at)) { fail("the server has no lists (make serve)"); return; }
		from_stick(LISTS, theirs, LISTS_ROOM);
		step = LISTS_THERE;
		return;
	case LISTS_THERE: if (stick_has(theirs)) step = NEXT_LIST; return;
	case NEXT_LIST: next_list(); return;
	case LIST_THERE:
		if (!stick_has(old)) return;
		if (strlen(old) == kind.size && crc32(old, kind.size) == kind.crc) { step = NEXT_LIST; return; }
		from_server(v.kind, list, LIST_ROOM);
		step = LIST_HERE;
		return;
	case LIST_HERE:
		if (!server_has(list)) return;
		list_size = fetch_size();
		if (list_size != kind.size || crc32(list, list_size) != kind.crc) { fail("the server's lists have changed"); return; }
		compare();
		return;
	case NEXT_FILE: next_file(); return;
	case FILE_GOES:
		if (!sends()) return;
		v.all++;
		bytes += file.size;
		step = NEXT_FILE;
		return;
	case LIST_GOES:
		if (!sends()) return;
		away = -1;
		next_away();
		return;
	case AWAY: {
		const enum stick_state s = stick_poll();
		if (s == STICK_BUSY) return;
		if (s != STICK_DONE) fail(stick_error());
		else next_away();
		return;
	}
	case LISTS_GO: if (sends()) finished(); return;
	}
}

bool fill_start(uint8_t *ram, size_t n)
{
	memset(&v, 0, sizeof v);
	if (!sid_bus_wired()) { printf("fill: not with this build: a SIDKick in the SID board's socket (SID=SIDKICK) and its wire back\n"); return false; }
	if (!settings.server[0]) { printf("fill: no server (@server)\n"); return false; }
	stick_ram = ram;
	ring = stick_ram + STICK_MEM;
	lists = (char *)ring + RING;
	theirs = lists + LISTS_ROOM;
	list = theirs + LISTS_ROOM;
	old = list + LIST_ROOM;
	olds = (uint32_t *)(void *)old;
	if (n < (size_t)((uint8_t *)old + LIST_ROOM - ram)) { printf("fill: no memory\n"); return false; }
	fetch_stop();
	sound_pause();
	sid_bus_snes(true);
	stick_memory_whole(stick_ram);
	step = START;
	v.phase = FILL_STARTS;
	bytes = 0;
	since = began = time_us_32();
	return true;
}

void fill_poll(void)
{
	const uint32_t from = time_us_32();

	while (v.phase > FILL_OFF && v.phase < FILL_DONE && time_us_32() - from < STAY_US) {
		go();
		sleep_us(50);
	}
}

void fill_stop(void)
{
	if (v.phase == FILL_OFF) return;
	if (v.phase < FILL_DONE) { fetch_stop(); stick_stop(); }
	stick_memory(NULL, 0);
	sid_bus_snes(false);
	sound_resume();
	keep_again();                   /* there is something new on it, perhaps */
	v.phase = FILL_OFF;
}

bool fill_busy(void) { return v.phase != FILL_OFF && (v.phase < FILL_DONE || time_us_32() - since < SHOW_US); }
const struct fill_view *fill_look(void) { return &v; }
