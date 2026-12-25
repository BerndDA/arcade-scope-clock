/* The games' records: the clock's side (src/system/times.c) and the games' (../kart/src/saves.c, for F-Zero, too) in turn,
 * now the one, now the other, with a SERVER that comes and goes, crashes and power cuts at random. What was driven gets to the SERVER; what is there is never
 * lost for times driven without it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CARRY_HOST
static int G;          /* the game of this round */
#define SAVES_GAME G
#include "../src/system/times.c"
#include "../../kart/src/saves.c"

#define CHECK(c, ...) do { if (!(c)) { printf("times_test: line %d, round %d: ", __LINE__, round_no); printf(__VA_ARGS__); printf("\n"); exit(1); } } while (0)

struct carry carry_ram[CARRY_GAMES];
struct settings settings;
static int round_no;
static uint64_t now;
static const char *wifi = "CONNECTED";
static uint8_t servers[CARRY_GAMES][CARRY_BYTES], want[CARRY_BYTES], got_put[CARRY_BYTES];
static bool server_on, has[CARRY_GAMES], putting, over;
static int asked;      /* for whose */
#define SERVER servers[G]
#define HAS has[G]
#define SRAM keeps[G].sram
#define KNOWN keeps[G].known
#define NEWS keeps[G].news
static uint32_t turns, size_is, puts_n;
static enum fetch_state fs;
static uint8_t *to;
static uint64_t done_at;

uint64_t time_us_64(void) { return now; }
const char *timesync_state(void) { return wifi; }
uint32_t fetch_turn(void) { return turns; }
uint32_t fetch_size(void) { return size_is; }
const char *fetch_error(void) { return server_on ? "the server answered 404" : "no connection (-14)"; }
void fetch_stop(void) { fs = FETCH_IDLE; turns++; }
static void begin(const char *u) { asked = 0; while (asked < CARRY_GAMES && (strncmp(u, "http://mac:8766/state/", 22) || strcmp(u + 22, name[asked]))) asked++; CHECK(asked < CARRY_GAMES, "%s", u); fs = FETCH_BUSY; turns++; done_at = now + 100000 + (uint64_t)(rand() % 300000); }
void fetch_start(const char *u, uint8_t *d, uint32_t max) { begin(u); putting = false; to = d; CHECK(max == CARRY_BYTES, "room"); }
void fetch_put(const char *u, const uint8_t *d, uint32_t n) { begin(u); putting = true; CHECK(n == CARRY_BYTES, "size"); memcpy(got_put, d, n); }
enum fetch_state fetch_poll(void)
{
	if (fs != FETCH_BUSY || now < done_at) return fs;
	if (!server_on || (!putting && !has[asked])) return fs = FETCH_FAILED;
	if (putting) { memcpy(servers[asked], got_put, CARRY_BYTES); has[asked] = true; puts_n++; }
	else { memcpy(to, servers[asked], CARRY_BYTES); size_is = CARRY_BYTES; }
	return fs = FETCH_DONE;
}

static void clock_starts(void)
{
	memset(keeps, 0, sizeof keeps);
	running = sending = false;
	fs = FETCH_IDLE; turns++;
	times_take();
}
static void clock_runs(int seconds)
{
	for (int i = 0; i < seconds * 50; i++) {
		now += 20000;
		if (!(rand() % 3000)) fetch_stop();        /* a scene takes the fetcher */
		times_poll();
	}
}
static void power_cut(void) { for (size_t i = 0; i < sizeof carry_ram; i++) ((uint8_t *)&carry_ram)[i] = (uint8_t)rand(); }

int main(void)
{
	static uint8_t game[CARRY_BYTES];
	int races = 0, cuts = 0, kept_back = 0;

	srand(1);
	strcpy(settings.ssid, "home");
	CHECK(times_ready(0) && times_ready(1) && times_ready(2), "it waits without a server");
	strcpy(settings.server, "mac:8766");
	CHECK(!times_ready(0) && !times_ready(1) && !times_ready(2), "it doesn't wait");
	power_cut();
	clock_starts();
	for (round_no = 0; round_no < 6000; round_no++) {
		G = rand() % CARRY_GAMES;
		server_on = rand() % 4;
		wifi = rand() % 10 ? "CONNECTED" : "RETRY";
		clock_runs(rand() % 3 ? 90 : rand() % 3);
		const bool sure = KNOWN && !NEWS;
		if (server_on && !strcmp(wifi, "CONNECTED") && sure) CHECK(!memcmp(SRAM, SERVER, sizeof SERVER) || !HAS, "the clock has others than the server");
		if (!(rand() % 6)) { power_cut(); cuts++; clock_starts(); continue; }
		if (!(rand() % 6)) { clock_starts(); continue; }           /* the clock crashes, or is flashed */

		/* into the game; the others' wait meanwhile */
		struct keep others[CARRY_GAMES];
		memcpy(others, keeps, sizeof others);
		const bool based = KNOWN, had = HAS;
		uint8_t before[CARRY_BYTES];
		memcpy(before, SRAM, sizeof before);
		times_hand();
		saves_begin();
		saves_load(game);
		CHECK(!memcmp(game, before, sizeof game), "the game has others than the clock");
		const int n = rand() % 3;
		for (int k = 0; k < n; k++) {
			for (int i = rand() % 30; i >= 0; i--) game[rand() % CARRY_BYTES] = (uint8_t)rand();
			game[0]++;
			for (int f = 0; f < 100; f++) saves_frame(game);
			CHECK(saves_done(), "not kept");
			races++;
			if (!(rand() % 5)) { saves_begin(); memset(game, 1, sizeof game); saves_load(game); }   /* the game crashes */
		}
		memcpy(want, game, sizeof want);
		if (!(rand() % 8)) { power_cut(); cuts++; clock_starts(); continue; }
		clock_starts();
		CHECK(!memcmp(SRAM, want, sizeof want), "lost on the way back");
		for (int o = 0; o < CARRY_GAMES; o++) if (o != G) CHECK(!memcmp(keeps[o].sram, others[o].sram, CARRY_BYTES) && keeps[o].known == others[o].known && keeps[o].news == others[o].news, "another game's lost on the way");
		if (rand() % 2) continue;                                  /* or at once into something else */
		if (!(rand() % 3)) { server_on = false; clock_runs(40); clock_starts(); }   /* the server is late, the clock crashes meanwhile */
		if (n) CHECK(!memcmp(SRAM, want, sizeof want), "lost while the server was off");
		uint8_t old[CARRY_BYTES];
		memcpy(old, SERVER, sizeof old);
		server_on = true;
		wifi = "CONNECTED";
		clock_runs(120);
		CHECK(KNOWN && !NEWS, "not there after two minutes");
		if (n && (based || !had)) CHECK(HAS && !memcmp(SERVER, want, sizeof want), "not on the server");
		if (n && !based && had) { CHECK(!memcmp(SERVER, old, sizeof old), "written over unseen"); kept_back++; }
		CHECK(!memcmp(SRAM, SERVER, sizeof SERVER) || !HAS, "the clock has others");
		over = !over;
	}
	printf("best times: %d changes, %u times stored, %d power cuts, %d times the server's kept: ok\n", races, (unsigned)puts_n, cuts, kept_back);
	return 0;
}
