/* The clock's and the games' saves on the stick (src/system/keep.c): a stick that loses its power in the middle of writing, at any
 * sector: what was stored before or what is stored now is found, never less. And the sessions: when, and how they end */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/system/keep.c"
#include "../../common/snes/sfile.c"

#define CHECK(c, ...) do { if (!(c)) { printf("keep_test: line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); exit(1); } } while (0)

static uint64_t now = 1000;
uint64_t time_us_64(void) { return now; }
static bool snes, paused, starts = true;
static uint64_t snes_at;
bool sid_bus_wired(void) { return true; }
void sid_bus_snes(bool on) { snes = on; snes_at = now; }
bool sid_bus_up(void) { return starts && now - snes_at > 300000; }
void sound_pause(void) { paused = true; }
void sound_resume(void) { paused = false; }
void files_stick_again(void) {}
static uint8_t *memory;
bool stick_memory(uint8_t *at, uint32_t n) { (void)n; memory = at; return true; }

/* ---- the stick */
static uint8_t disk[2 * SLOT], spare[STICK_SPARE];
static bool there, plugged = true;
static int dies = -1;           /* after so many sectors */
static enum stick_state is;
static uint64_t done;
static struct { bool write; uint8_t *to; const uint8_t *from; uint32_t at, n, size; } job;
static uint32_t size_is;
uint8_t *stick_spare(void) { return spare; }
void stick_stop(void) { is = STICK_IDLE; }
uint32_t stick_size(void) { return size_is; }
bool stick_has_not(void) { return plugged && !there; }
bool stick_none(void) { return !plugged; }
const char *stick_error(void) { return "no USB stick"; }
static void begins(const char *n) { CHECK(snes && !strcmp(n, "scope-clock/state/kart"), "%s", n); is = STICK_BUSY; done = now + 30000; }
void stick_get(const char *n, uint8_t *to, uint32_t max) { begins(n); CHECK(max == sizeof disk, "room"); job.write = false; job.to = to; }
void stick_put(const char *n, uint32_t at, const uint8_t *d, uint32_t len, uint32_t size) { begins(n); job.write = true; job.from = d; job.at = at; job.n = len; job.size = size; }
enum stick_state stick_poll(void)
{
	if (is != STICK_BUSY || now < done) return is;
	if (!plugged) return is = STICK_FAILED;
	if (!job.write) {
		if (!there) return is = STICK_FAILED;
		memcpy(job.to, disk, size_is = sizeof disk);
		return is = STICK_DONE;
	}
	CHECK(job.size == sizeof disk && job.at + job.n <= sizeof disk && job.at % 512 == 0, "where it writes");
	if (!there) { memset(disk, 0, sizeof disk); there = true; }
	for (uint32_t i = 0; i < job.n; i += 512) {
		if (dies >= 0 && dies-- == 0) {         /* this sector: old, new or rubbish */
			const int k = rand() % 3;
			for (int b = 0; b < 512 && k; b++) disk[job.at + i + (uint32_t)b] = k == 1 ? job.from[i + (uint32_t)b] : (uint8_t)rand();
			return is = STICK_FAILED;
		}
		memcpy(disk + job.at + i, job.from + i, 512);
	}
	return is = STICK_DONE;
}

static enum stick_state runs(void)
{
	enum stick_state s;
	while ((s = keep_look()) == STICK_BUSY) { now += 20000; keep_poll(true, true, false); }
	return s;
}

int main(void)
{
	static uint8_t was[2052], is_now[2052], got[2053];
	int cuts = 0;

	/* a session: only when it is quiet and wanted */
	keep_poll(false, true, false); keep_poll(true, false, false);
	CHECK(!snes && !paused, "nobody asked for it");
	for (int i = 0; i < 100 && !keep_open(); i++) { keep_poll(true, true, false); now += 20000; }
	CHECK(keep_open() && paused, "no session");
	keep_get("/state/kart", got, sizeof got);
	CHECK(runs() == STICK_FAILED && strstr(keep_error(), "404") && keep_expected(), "a file from nowhere");
	for (int i = 0; i < 20000; i++) {
		const uint32_t n = i % 2 ? sizeof was : 1 + (uint32_t)rand() % (uint32_t)sizeof was;
		for (uint32_t k = 0; k < sizeof is_now; k++) is_now[k] = (uint8_t)rand();
		if (!(i % 10)) { keep_leave(); now += 3000000; for (int k = 0; k < 100 && !keep_open(); k++) { keep_poll(true, true, false); now += 20000; } }
		const bool cut = i && !(rand() % 3);
		dies = cut ? rand() % 5 : -1;
		static uint32_t was_n;
		keep_put("/state/kart", is_now, n);
		const enum stick_state s = runs();
		CHECK(s == (cut ? STICK_FAILED : STICK_DONE), "round %d: %s", i, keep_error());
		dies = -1;
		cuts += cut;
		keep_get("/state/kart", got, sizeof got);
		CHECK(runs() == STICK_DONE, "round %d: lost: %s", i, keep_error());
		const bool newer = keep_size() == n && !memcmp(got, is_now, n);
		CHECK(newer || (cut && keep_size() == was_n && !memcmp(got, was, was_n)), "round %d: neither the new nor the old", i);
		if (newer) { memcpy(was, is_now, sizeof was); was_n = n; }
	}
	keep_get("/state/kart", got, 1);
	CHECK(runs() == STICK_FAILED, "no room");
	/* over as soon as there is nothing to do, or somebody is at the clock */
	for (int i = 0; i < 20; i++) { keep_poll(true, false, false); now += 20000; }
	CHECK(!snes && !paused && !keep_open(), "it stays");
	now += 3000000;
	keep_poll(true, true, false);
	CHECK(snes && paused, "not again");
	keep_poll(false, true, false);
	CHECK(!snes && !paused, "not at once");
	/* for a game's file: nothing that is kept meanwhile, and its memory is given back at the end */
	now += 3000000;
	for (int i = 0; i < 100 && !keep_ready(); i++) { keep_poll(true, true, true); now += 20000; }
	CHECK(keep_ready() && !keep_open(), "a session for files");
	stick_memory(spare, sizeof spare);
	is = STICK_BUSY;
	keep_leave();
	CHECK(!memory && is == STICK_IDLE && !snes && !paused, "the stick goes on writing");
	/* no stick: once, then not until somebody asks */
	plugged = false;
	now += 3000000;
	for (int i = 0; i < 100 && !keep_open(); i++) { keep_poll(true, true, false); now += 20000; }
	keep_get("/state/kart", got, sizeof got);
	CHECK(runs() == STICK_FAILED || !snes, "no stick");
	for (int i = 0; i < 500; i++) { keep_poll(true, true, false); now += 20000; CHECK(!snes, "again and again"); }
	CHECK(!keep_expected(), "still expected");
	plugged = true; starts = false;
	keep_again();
	for (int i = 0; i < 500; i++) { keep_poll(true, true, false); now += 20000; }
	CHECK(!keep_expected() && !snes && !paused, "a SIDKick that doesn't start");
	printf("kept on the stick: 20000 times stored, %d power cuts: ok\n", cuts);
	return 0;
}
