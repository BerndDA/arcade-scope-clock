/* See keep.h */
#include "keep.h"

#include <stdio.h>
#include <string.h>

#include "files.h"
#include "pico/stdlib.h"
#include "sfile.h"
#include "sid_bus.h"
#include "sound.h"

#define SLOT SFILE_BYTES
#define HEAD 16u
#define START_US 4000000u       /* so long the SIDKick may start */
#define IDLE_US 200000u         /* nothing more to do: over */
#define LONG_US 20000000u       /* it takes too long: over, and not again for REST_US */
#define REST_US 60000000u
#define BREAK_US 2000000u       /* between two: the SID needs half a second */

_Static_assert(2 * SLOT <= STICK_SPARE, "a file fits");

static enum stick_state state;          /* of a file that is kept */

/* ---- The session */
static enum { OFF, STARTS, OPEN } session;
static uint32_t since, last, rest;      /* us */
static bool gone;                       /* there is no stick */
static bool for_files;

bool keep_expected(void) { return sid_bus_wired() && !gone; }
bool keep_ready(void) { return session == OPEN && !gone; }
bool keep_open(void) { return keep_ready() && !for_files; }
void keep_none(void) { gone = true; }
void keep_again(void) { gone = false; rest = 0; files_stick_again(); }

void keep_leave(void)
{
	if (session == OFF) return;
	state = STICK_IDLE;
	stick_stop();                           /* whoever asked */
	stick_memory(NULL, 0);
	sid_bus_snes(false);
	sound_resume();
	session = OFF;
	since = time_us_32();
}

void keep_goes_on(void) { if (session == OPEN) since = time_us_32(); }

void keep_poll(bool quiet, bool wants, bool files)
{
	const uint32_t now = time_us_32();

	for_files = files;
	if (session == OFF) {
		if (!quiet || !wants || !keep_expected() || (rest && now - since < rest)) return;
		sound_pause();
		sid_bus_snes(true);
		session = STARTS;
		since = now;
		rest = BREAK_US;
		return;
	}
	if (!quiet) { keep_leave(); return; }
	if (session == STARTS) {
		if (sid_bus_up()) { session = OPEN; last = now; }
		else if (now - since > START_US) {
			printf("keep: the SIDKick doesn't start as the SNES' sound chip\n");
			gone = true;
			keep_leave();
		}
		return;
	}
	if (wants) last = now;
	if (now - since > LONG_US) rest = REST_US;
	if (gone || now - last > IDLE_US || now - since > LONG_US) keep_leave();
}

/* ---- A file */
static enum { READS, WRITES } step;
static uint8_t *dest;
static const uint8_t *data;             /* NULL: it is asked for */
static uint32_t room, size;
static char name[SFILE_NAME + 1];
static const char *error = "";

static uint32_t sum(const uint8_t *s, uint32_t n) { return sload_crc(sload_crc(0, s, 12), s + HEAD, n); }
static bool whole(const uint8_t *s)
{
	const uint32_t n = sfile_get(s + 8);
	return !memcmp(s, "KEPT", 4) && n <= SLOT - HEAD && sfile_get(s + 12) == sum(s, n);
}
/* The slot with the newer contents, -1: none has any */
static int newest(const uint8_t *f)
{
	const bool a = whole(f), b = whole(f + SLOT);

	if (a && b) return (int32_t)(sfile_get(f + SLOT + 4) - sfile_get(f + 4)) > 0;
	return a ? 0 : b ? 1 : -1;
}

static void begin(const char *path)
{
	keep_stop();
	size = 0;
	snprintf(name, sizeof name, FILES_STICK_FOLDER "%s", path);
	stick_get(name, stick_spare(), 2 * SLOT);
	step = READS;
	state = STICK_BUSY;
}
void keep_get(const char *path, uint8_t *to, uint32_t max) { data = NULL; dest = to; room = max; begin(path); }
void keep_put(const char *path, const uint8_t *d, uint32_t n) { data = d; room = n; begin(path); }
void keep_stop(void)
{
	if (state == STICK_BUSY) stick_stop();
	state = STICK_IDLE;
}
uint32_t keep_size(void) { return size; }
const char *keep_error(void) { return error; }

static enum stick_state over(enum stick_state s, const char *why)
{
	stick_stop();
	error = why;
	return state = s;
}

enum stick_state keep_look(void)
{
	uint8_t *const f = stick_spare();

	if (state != STICK_BUSY) return state;
	const enum stick_state s = stick_poll();
	if (s == STICK_BUSY) return s;
	const bool none = s == STICK_FAILED && stick_has_not();
	if (s == STICK_FAILED && !none) {
		if (stick_none()) gone = true;
		return over(s, stick_error());
	}
	if (step == WRITES) return over(none ? STICK_FAILED : STICK_DONE, "not written");
	const bool empty = none || stick_size() != 2 * SLOT;    /* (another's file of that name: writing says what is wrong) */
	const int k = empty ? -1 : newest(f);
	if (!data) {
		if (k < 0) return over(STICK_FAILED, "the stick has none (404)");
		size = sfile_get(f + (uint32_t)k * SLOT + 8);
		if (size > room) return over(STICK_FAILED, "too large");
		memcpy(dest, f + (uint32_t)k * SLOT + HEAD, size);
		return over(STICK_DONE, "");
	}
	if (room > SLOT - HEAD) return over(STICK_FAILED, "too large");
	const uint32_t number = k < 0 ? 1 : sfile_get(f + (uint32_t)k * SLOT + 4) + 1, to = k == 0 ? SLOT : 0;
	uint8_t *const d = f + to;
	memset(d, 0, SLOT);
	memcpy(d, "KEPT", 4);
	sfile_put(d + 4, number);
	sfile_put(d + 8, room);
	memcpy(d + HEAD, data, room);
	sfile_put(d + 12, sum(d, room));
	size = room;
	step = WRITES;
	stick_put(name, to, d, SLOT, 2 * SLOT);
	return STICK_BUSY;
}
