/* The server's files, see remote.h */
#include "remote.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "crc32.h"
#include "fetch.h"
#include "files.h"
#include "keep.h"
#include "mode.h"
#include "pico/rand.h"
#include "pico/stdlib.h"
#include "stick.h"
#include "timesync.h"

#define RETRY_US 5000000

static enum remote_state state;
static const char *kind;
static char part[16];           /* the list in use: the kind, or one of its further ones (remote.h) */
static bool shuffled;
static char error[48];
static uint64_t retry_at;

static struct { uint32_t size : 20, group : 12, crc; } list[REMOTE_MAX] MODE_VAR(remote);
static uint16_t order[REMOTE_MAX] MODE_VAR(remote);
static uint8_t own[REMOTE_ROOM] MODE_VAR(remote_buf);
static uint8_t *arena;           /* the files' memory */
static uint32_t room;
static int count, cur;           /* cur: the place in order[] */
static int lists;                /* further ones, for the random order */
static int want;                 /* the random order begins with this file; -1: any */
static bool further;            /* they may be taken */
static bool chosen;              /* which one: it is on its way */
static const uint8_t *file;      /* the chosen one */
static int getting, ahead;       /* places in order[]: on its way, here before its time; -1: none */
static uint8_t *getting_at, *ahead_at;
static bool tried;               /* the next one was asked for: not again until another is chosen */

/* From the stick (remote_sessions) */
#define KEPT 32
static bool by_sessions, names;  /* names: no files */
static bool had;                 /* there was one with files, once */
static uint8_t *limit;           /* so far its memory may go */
static struct { uint16_t i; uint32_t at; } kept[KEPT];   /* the files that are here: which of the list, where in the arena */
static int nkept;
static int dir = 1;              /* the way through the order */

/* first: a file's number in the list, chosen now; -1: any */
static void make_order(int first)
{
	if (first >= count) first = -1;
	for (int i = 0; i < count; i++) order[i] = (uint16_t)i;
	if (!shuffled) {
		cur = first < 0 ? 0 : first;
		return;
	}
	for (int i = count - 1; i > 0; i--) {   /* Fisher-Yates */
		int j = (int)(get_rand_32() % (uint32_t)(i + 1));
		uint16_t t = order[i];
		order[i] = order[j];
		order[j] = t;
	}
	cur = 0;
	for (int i = 0; i < count && first >= 0; i++) {
		if (order[i] != first) continue;
		order[i] = order[0];
		order[0] = (uint16_t)first;
		break;
	}
}

static void fail(const char *why)
{
	fetch_stop();
	getting = ahead = -1;
	file = NULL;
	snprintf(error, sizeof error, "%s", why);
	printf("%s: %s: %s\n", kind, files_name(), why);
	retry_at = time_us_64() + RETRY_US;
	state = REMOTE_FAILED;
}

/* n: 0 the first, else a further one, kind and two letters */
static void get_list(int n)
{
	char url[96];

	if (n) snprintf(part, sizeof part, "%.12s%c%c", kind, 'a' + (n - 1) / 26, 'a' + (n - 1) % 26);
	else snprintf(part, sizeof part, "%.12s", kind);
	nkept = 0;
	const uint32_t most = by_sessions && (uint32_t)(limit - arena) < room + STICK_MEM ? (uint32_t)(limit - arena) - STICK_MEM : room;
	if (by_sessions) stick_memory(arena + most, (uint32_t)(limit - arena) - most);
	snprintf(url, sizeof url, FILES_STICK_URL "%s.txt", part);
	getting = ahead = -1;
	file = NULL;
	count = 0;
	fetch_start(url, arena, most - 1);
	state = REMOTE_INDEX;
}

/* One of them all, at random */
static int any_list(void) { return (int)(get_rand_32() % (uint32_t)(lists + 1)); }

static const uint8_t *here(int place)
{
	for (int k = 0; k < nkept; k++) if (kept[k].i == order[place]) return arena + kept[k].at;
	return NULL;
}
/* Behind the last one */
static uint32_t filled(void) { return nkept ? (kept[nkept - 1].at + list[kept[nkept - 1].i].size + 7) & ~7u : 0; }

static void get(int place, uint8_t *at)
{
	char url[96];

	snprintf(url, sizeof url, FILES_STICK_URL "%s/%08lx", part, (unsigned long)list[order[place]].crc);
	getting = place;
	getting_at = at;
	fetch_start(url, at, list[order[place]].size);
}

/* The one that was fetched is what the index says */
static bool got_it(void)
{
	const uint32_t size = list[order[getting]].size;

	return fetch_size() == size && crc32(getting_at, size) == list[order[getting]].crc;
}

bool remote_index(const char **p)
{
	if (strncmp(*p, "SCOPE1 ", 7)) return false;
	*p += strcspn(*p, "\n");
	*p += **p == '\n';
	return true;
}

bool remote_next(const char **p, struct remote_line *l)
{
	char *end;

	l->size = strtoul(*p, &end, 10);
	if (end == *p || *end != ' ') return false;
	const char *const crc = end + 1;
	l->crc = strtoul(crc, &end, 16);
	if (end != crc + 8 || *end != ' ') return false;
	l->name = end + 1;
	l->len = (int)strcspn(l->name, "\n");
	*p = l->name + l->len;
	*p += **p == '\n';
	return true;
}

/* text ends with a 0 */
static bool read_index(const char *text)
{
	const char *group = NULL;
	size_t group_len = 0;
	unsigned groups = 0;
	struct remote_line l;

	count = 0;
	const char *const head = text;
	if (!remote_index(&text)) return false;
	if (!chosen) {
		char *end;
		strtoul(head + 7, &end, 10);
		const unsigned long n = *end == ' ' ? strtoul(end, NULL, 10) : 0;
		lists = shuffled && further && n <= REMOTE_LISTS ? (int)n : 0;
	}
	while (remote_next(&text, &l)) {
		if (!l.size || l.size > room) continue;
		if (count == REMOTE_MAX) {
			printf("%s: only the first %d of the server's\n", kind, REMOTE_MAX);
			break;
		}
		const size_t len = strcspn(l.name, "/\n");
		if (!group || l.name[len] != '/' || len != group_len || memcmp(l.name, group, len)) groups++;
		group = l.name;
		group_len = len;
		list[count].size = l.size & 0xFFFFF;
		list[count].group = groups & 0xFFF;
		list[count++].crc = l.crc;
	}
	return !*text || count;
}

static void ready(const uint8_t *at)
{
	file = at;
	tried = false;
	state = REMOTE_READY;
}

/* The chosen one: here already, on its way, or to fetch */
static bool open_file(bool again)
{
	const bool is_ahead = ahead == cur && !again;

	if (names) {
		state = REMOTE_READY;
		return true;
	}
	if (by_sessions) {
		const uint8_t *const f = again ? NULL : here(cur);
		if (getting >= 0 && (f || getting != cur)) {
			fetch_stop();
			getting = -1;
		}
		if (f) {
			keep_leave();
			ready(f);
			return true;
		}
		if (getting < 0) nkept = 0;
		file = NULL;
		state = REMOTE_FILE;
		return false;
	}
	ahead = -1;
	if (is_ahead) {
		ready(ahead_at);
		return true;
	}
	file = NULL;
	if (getting != cur) get(cur, arena);
	state = REMOTE_FILE;
	return false;
}

/* The stick can't help: as if there were none, until the scene starts again */
static void no_stick(void)
{
	fetch_stop();
	keep_leave();
	by_sessions = names = false;
	nkept = 0;
	getting = -1;
	state = REMOTE_WIFI;
}
/* A fetch failed. True: only since the session ended, so in the next one */
static bool once_more(void)
{
	getting = -1;
	if (keep_ready() || !keep_expected()) {
		printf("%s: the stick: %s\n", part, fetch_error());
		no_stick();
		return false;
	}
	fetch_stop();
	return true;
}

/* The chosen file and the next ones, as long as there is room, one after the other. True: all are here */
static bool collect(enum fetch_state s)
{
	if (getting >= 0) {
		if (s == FETCH_FAILED) once_more();
		if (s != FETCH_DONE) return false;
		if (!got_it()) {
			printf("%s: a damaged file on the stick\n", part);
			no_stick();
			return false;
		}
		kept[nkept].i = order[getting];
		kept[nkept++].at = (uint32_t)(getting_at - arena);
		getting = -1;
		fetch_stop();
	}
	if (!keep_ready()) {
		if (!keep_expected()) no_stick();
		return false;
	}
	int p = cur;
	for (int n = 0; n < count && here(p); n++) {
		p += dir;
		if (lists && (p < 0 || p >= count)) return true;        /* (another list comes then) */
		p = (p + count) % count;
	}
	if (here(p) || nkept == KEPT) return true;
	uint8_t *const at = arena + filled(), *const end = at + ((list[order[p]].size + 7) & ~7u);
	/* the chosen one with what room there is, the others only beside a large ring */
	if (nkept && (filled() + list[order[p]].size > room || end + STICK_MEM > limit)) return true;
	if (end > limit || !stick_memory(end, (uint32_t)(limit - end))) {
		printf("%s: no room for the stick's memory beside a file\n", part);
		no_stick();
		return false;
	}
	get(p, at);
	return false;
}

void remote_sessions(uint32_t behind)
{
	limit = arena == own ? mode_ram_list() : arena + room + behind;
	if (had) keep_again();                  /* it was pulled out, perhaps */
	by_sessions = keep_expected();
}
void remote_names(void) { names = by_sessions; }
bool remote_by_stick(void) { return by_sessions && remote_listed(); }
bool remote_wants_stick(void)
{
	return by_sessions && (state == REMOTE_WIFI || state == REMOTE_INDEX || state == REMOTE_FILE);
}

void remote_start(const char *k, bool s, int place, uint8_t *to, uint32_t bytes)
{
	by_sessions = names = false;
	nkept = 0;
	dir = 1;
	arena = to ? to : own;
	room = to ? bytes : sizeof own;
	kind = k;
	lists = 0;
	further = true;
	shuffled = s;
	want = place;
	cur = place < 0 ? 0 : place;
	count = 0;
	getting = ahead = -1;
	file = NULL;
	state = REMOTE_WIFI;
}

void remote_stop(void)
{
	if (state != REMOTE_OFF) fetch_stop();   /* it writes into the shared RAM */
	state = REMOTE_OFF;
	file = NULL;
	count = 0;
}

bool remote_poll(void)
{
	enum fetch_state s = FETCH_IDLE;

	if (state == REMOTE_INDEX || (state != REMOTE_OFF && getting >= 0)) s = fetch_poll();
	switch (state) {
	case REMOTE_WIFI: {
		if (by_sessions && !keep_expected()) no_stick();
		if (by_sessions ? !keep_ready() : !files_ready()) return false;
		chosen = false;
		get_list(0);
		return false;
	}
	case REMOTE_INDEX:
		if (s == FETCH_FAILED && by_sessions) {
			if (once_more()) state = REMOTE_WIFI;
			return false;
		}
		if (s == FETCH_FAILED) fail(fetch_error());
		if (s != FETCH_DONE) return false;
		arena[fetch_size()] = 0;
		if (!read_index((const char *)arena)) {
			count = 0;
			if (by_sessions) {
				no_stick();
				return false;
			}
			fail("no list of files there");
			return false;
		}
		if (!chosen && lists) {
			const int n = any_list();
			chosen = true;
			if (n) {
				get_list(n);
				return false;
			}
		}
		if (!count) {
			fail("no files there");
			return false;
		}
		fetch_stop();   /* free for notes.c */
		if (by_sessions && !names && files_from() != FROM_STICK) {     /* the stick hasn't got them: no pauses for it */
			by_sessions = false;
			keep_leave();
		}
		printf("%s: %d from %s\n", part, count, files_name());
		make_order(shuffled ? want : cur);
		want = -1;
		return open_file(false) && names;
	case REMOTE_FILE:
		if (by_sessions) {
			if (!collect(s)) return false;
			had = true;
			printf("%s: %d files, %lu bytes from the stick\n", part, nkept, (unsigned long)filled());
			keep_leave();
			ready(here(cur));
			return true;
		}
		if (s == FETCH_FAILED) fail(fetch_error());
		if (s != FETCH_DONE) return false;
		if (!got_it()) {
			fail("a damaged file");
			return false;
		}
		getting = -1;
		fetch_stop();
		ready(getting_at);
		return true;
	case REMOTE_READY:
		if (by_sessions) return false;
		if (s == FETCH_DONE && got_it()) {
			ahead = getting;
			ahead_at = getting_at;
		}
		if (s == FETCH_DONE || s == FETCH_FAILED) {   /* failed: once more when it is chosen */
			getting = -1;
			fetch_stop();
		}
		if (!tried && count > 1 && !(lists && cur == count - 1)) {
			tried = true;
			const int next = (cur + 1) % count;
			const uint32_t size = list[order[next]].size;
			if (size + list[order[cur]].size <= room) get(next, file == arena ? arena + room - size : arena);
		}
		return false;
	case REMOTE_FAILED:
		if (time_us_64() >= retry_at) state = REMOTE_WIFI;
		return false;
	default:
		return false;
	}
}

bool remote_step(int by)
{
	if (!remote_listed()) return false;
	if (lists && by > 0 && cur + by >= count) {     /* played through: another list */
		if (by_sessions) state = REMOTE_WIFI;   /* in the next session */
		else get_list(any_list());
		return false;
	}
	cur = (cur + by + count) % count;
	dir = by < 0 ? -1 : 1;
	return open_file(!by);
}

void remote_further(bool on) { further = on; }

void remote_shuffle(bool on)
{
	if (on == shuffled || state == REMOTE_OFF) return;
	shuffled = on;
	if (!count) {                   /* the list is still to come */
		if (!on) cur = want < 0 ? 0 : want;
		want = -1;
		return;
	}
	const bool its = getting == cur;
	if (getting >= 0 && !its) {     /* the next one, which is another now */
		fetch_stop();
		getting = -1;
	}
	ahead = -1;
	tried = false;
	make_order(order[cur]);
	if (its) getting = cur;
}

int remote_next_group(void)
{
	if (!remote_listed()) return 0;
	for (int n = 1; n < count; n++) {
		const int i = (cur + n) % count;
		if (list[order[i]].group != list[order[cur]].group || (!i && !shuffled)) return n;
	}
	return shuffled && count > 1;
}

enum remote_state remote_state(void) { return state; }
bool remote_listed(void) { return state == REMOTE_FILE || state == REMOTE_READY; }
int remote_place(void) { return cur; }
int remote_number(void) { return remote_listed() ? order[cur] : 0; }
int remote_count(void) { return count; }
uint32_t remote_crc(void) { return remote_listed() ? list[order[cur]].crc : 0; }
const char *remote_error(void) { return error; }

const uint8_t *remote_file(uint32_t *size)
{
	*size = file ? list[order[cur]].size : 0;
	return file;
}

void remote_waits(char *s, size_t n)
{
	const char *w = timesync_state();

	if (!files_any()) snprintf(s, n, "NO SERVER: @SERVER");
	else if (files_ready()) snprintf(s, n, "LOADING");
	else snprintf(s, n, strcmp(w, "OFF") ? "WI-FI %s" : "NO WI-FI: @WIFI", w);
}

void remote_hint(char *s, size_t n)
{
	if (state == REMOTE_FAILED) snprintf(s, n, "%s", error);
	else if (by_sessions) snprintf(s, n, "LOADING");
	else remote_waits(s, n);
}
