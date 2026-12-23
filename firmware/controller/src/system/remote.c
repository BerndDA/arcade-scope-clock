/* The server's files, see remote.h */
#include "remote.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "crc32.h"
#include "fetch.h"
#include "mode.h"
#include "pico/rand.h"
#include "pico/stdlib.h"
#include "settings.h"
#include "timesync.h"

#define RETRY_US 5000000

static enum remote_state state;
static const char *kind;
static bool shuffled;
static char error[48];
static uint64_t retry_at;

static struct { uint32_t size : 20, group : 12, crc; } list[REMOTE_MAX] MODE_VAR(remote);
static uint16_t order[REMOTE_MAX] MODE_VAR(remote);
static uint8_t own[REMOTE_ROOM] MODE_VAR(remote_buf);
static uint8_t *arena;           /* the files' memory */
static uint32_t room;
static int count, cur;           /* cur: the place in order[] */
static const uint8_t *file;      /* the chosen one */
static int getting, ahead;       /* places in order[]: on its way, here before its time; -1: none */
static uint8_t *getting_at, *ahead_at;
static bool tried;               /* the next one was asked for: not again until another is chosen */

static void make_order(void)
{
	for (int i = 0; i < count; i++) order[i] = (uint16_t)i;
	if (!shuffled) {
		if (cur >= count) cur = 0;
		return;
	}
	for (int i = count - 1; i > 0; i--) {   /* Fisher-Yates */
		int j = (int)(get_rand_32() % (uint32_t)(i + 1));
		uint16_t t = order[i];
		order[i] = order[j];
		order[j] = t;
	}
	cur = 0;
}

static void fail(const char *why)
{
	fetch_stop();
	getting = ahead = -1;
	file = NULL;
	snprintf(error, sizeof error, "%s", why);
	printf("%s: %s: %s\n", kind, settings.server, why);
	retry_at = time_us_64() + RETRY_US;
	state = REMOTE_FAILED;
}

static void get(int place, uint8_t *at)
{
	char url[96];

	snprintf(url, sizeof url, "http://%s/%s/%08lx", settings.server, kind, (unsigned long)list[order[place]].crc);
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
	if (!remote_index(&text)) return false;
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
	const bool here = ahead == cur && !again;

	ahead = -1;
	if (here) {
		ready(ahead_at);
		return true;
	}
	file = NULL;
	if (getting != cur) get(cur, arena);
	state = REMOTE_FILE;
	return false;
}

void remote_start(const char *k, bool s, int place, uint8_t *to, uint32_t bytes)
{
	arena = to ? to : own;
	room = to ? bytes : sizeof own;
	kind = k;
	shuffled = s;
	cur = place;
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
		char url[96];
		if (!settings.server[0] || strcmp(timesync_state(), "CONNECTED")) return false;
		snprintf(url, sizeof url, "http://%s/%s.txt", settings.server, kind);
		fetch_start(url, arena, room - 1);
		state = REMOTE_INDEX;
		return false;
	}
	case REMOTE_INDEX:
		if (s == FETCH_FAILED) fail(fetch_error());
		if (s != FETCH_DONE) return false;
		arena[fetch_size()] = 0;
		if (!read_index((const char *)arena)) {
			count = 0;
			fail("no list of files there");
			return false;
		}
		if (!count) {
			fail("no files there");
			return false;
		}
		fetch_stop();   /* free for notes.c */
		printf("%s: %d from %s\n", kind, count, settings.server);
		make_order();
		open_file(false);
		return false;
	case REMOTE_FILE:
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
		if (s == FETCH_DONE && got_it()) {
			ahead = getting;
			ahead_at = getting_at;
		}
		if (s == FETCH_DONE || s == FETCH_FAILED) {   /* failed: once more when it is chosen */
			getting = -1;
			fetch_stop();
		}
		if (!tried && count > 1) {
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
	cur = (cur + by + count) % count;
	return open_file(!by);
}

int remote_next_group(void)
{
	if (!remote_listed()) return 0;
	for (int n = 1; n < count; n++) {
		const int i = (cur + n) % count;
		if (list[order[i]].group != list[order[cur]].group || !i) return n;
	}
	return 0;
}

enum remote_state remote_state(void) { return state; }
bool remote_listed(void) { return state == REMOTE_FILE || state == REMOTE_READY; }
int remote_place(void) { return cur; }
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

	if (!settings.server[0]) snprintf(s, n, "NO SERVER: @SERVER");
	else if (!strcmp(w, "CONNECTED")) snprintf(s, n, "LOADING");
	else snprintf(s, n, strcmp(w, "OFF") ? "WI-FI %s" : "NO WI-FI: @WIFI", w);
}

void remote_hint(char *s, size_t n)
{
	if (state == REMOTE_FAILED) snprintf(s, n, "%s", error);
	else remote_waits(s, n);
}
