/* The games' records: the clock's side (src/system/times.c) and the games' (../kart/src/saves.c, for F-Zero, too) in turn,
 * now the one, now the other, with a server and a gamepad that come and go, crashes and power cuts at random. What was driven gets to
 * both that are there; what is there is never lost for times driven without it, and nothing is stored where nobody looked. */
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
static struct store { uint8_t file[FILE_BYTES]; uint32_t size; bool has, seen; } stores[PLACES][CARRY_GAMES];
static uint8_t want[CARRY_BYTES], got_put[FILE_BYTES];
static bool on[PLACES], putting;
static int asked, asked_at;     /* for whose, and where */
#define SRAM keeps[G].sram
#define KNOWN keeps[G].known
#define NEWS keeps[G].news
static uint32_t turns, size_is, puts_n;
static enum fetch_state fs;
static uint8_t *to;
static uint64_t done_at;

uint64_t time_us_64(void) { return now; }
const char *timesync_state(void) { return wifi; }
bool files_pad(void) { return on[ON_PAD]; }
uint32_t fetch_turn(void) { return turns; }
uint32_t fetch_size(void) { return size_is; }
const char *fetch_error(void) { return on[asked_at] ? "the server answered 404" : "no connection (-14)"; }
void fetch_stop(void) { fs = FETCH_IDLE; turns++; }
static void begin(const char *u)
{
	static const char *const base[PLACES] = {"http://pad/state/", "http://mac:8766/state/"};
	asked_at = strncmp(u, base[ON_PAD], strlen(base[ON_PAD])) ? ON_SERVER : ON_PAD;
	const char *f = u + strlen(base[asked_at]);
	CHECK(!strncmp(u, base[asked_at], strlen(base[asked_at])), "%s", u);
	for (asked = 0; asked < CARRY_GAMES && strcmp(f, name[asked]); asked++) ;
	CHECK(asked < CARRY_GAMES, "%s", u);
	fs = FETCH_BUSY;
	turns++;
	done_at = now + 100000 + (uint64_t)(rand() % 300000);
}
void fetch_start(const char *u, uint8_t *d, uint32_t max) { begin(u); putting = false; to = d; CHECK(max == FILE_BYTES, "room"); }
void fetch_put(const char *u, const uint8_t *d, uint32_t n) { begin(u); putting = true; CHECK(n == FILE_BYTES, "size"); memcpy(got_put, d, n); }
static uint32_t gen_of(const struct store *s) { return s->size == FILE_BYTES ? get32(s->file + CARRY_BYTES) : 0; }
enum fetch_state fetch_poll(void)
{
	if (fs != FETCH_BUSY || now < done_at) return fs;
	struct store *const s = &stores[asked_at][asked];
	if (on[asked_at]) s->seen = true;
	if (!on[asked_at] || (!putting && !s->has)) return fs = FETCH_FAILED;
	if (putting) {
		CHECK(s->seen, "stored where nobody looked");
		CHECK(!s->has || get32(got_put + CARRY_BYTES) > gen_of(s), "an older one stored over a newer");
		memcpy(s->file, got_put, s->size = FILE_BYTES);
		s->has = true;
		puts_n++;
	} else memcpy(to, s->file, size_is = s->size);
	return fs = FETCH_DONE;
}

static void clock_starts(void)
{
	memset(keeps, 0, sizeof keeps);
	running = sending = false;
	for (int p = 0; p < PLACES; p++) for (int g = 0; g < CARRY_GAMES; g++) stores[p][g].seen = false;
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
	int races = 0, cuts = 0, kept_back = 0, moved = 0;

	srand(1);
	strcpy(settings.ssid, "home");
	CHECK(times_ready(0) && times_ready(1) && times_ready(2), "it waits without a server");
	strcpy(settings.server, "mac:8766");
	CHECK(!times_ready(0) && !times_ready(1) && !times_ready(2), "it doesn't wait");
	/* one from before the gamepad had any: without its generation */
	memset(stores[ON_SERVER][0].file, 7, stores[ON_SERVER][0].size = CARRY_BYTES);
	stores[ON_SERVER][0].has = true;
	power_cut();
	clock_starts();
	for (round_no = 0; round_no < 6000; round_no++) {
		G = rand() % CARRY_GAMES;
		on[ON_PAD] = rand() % 3;
		on[ON_SERVER] = rand() % 3;
		wifi = rand() % 10 ? "CONNECTED" : "RETRY";
		clock_runs(rand() % 3 ? 90 : rand() % 3);
		if (!strcmp(wifi, "CONNECTED") && times_ready(G) && KNOWN && !NEWS)
			for (int p = 0; p < PLACES; p++) if (on[p] && stores[p][G].seen && stores[p][G].has && gen_of(&stores[p][G]) == keeps[G].gen) CHECK(!memcmp(SRAM, stores[p][G].file, CARRY_BYTES), "the clock has others than %s", place_name[p]);
		if (!(rand() % 6)) { power_cut(); cuts++; clock_starts(); continue; }
		if (!(rand() % 6)) { clock_starts(); continue; }           /* the clock crashes, or is flashed */

		/* into the game; the others' wait meanwhile */
		struct keep others[CARRY_GAMES];
		memcpy(others, keeps, sizeof others);
		const bool based = KNOWN;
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
		for (int o = 0; o < CARRY_GAMES; o++) if (o != G) CHECK(!memcmp(keeps[o].sram, others[o].sram, CARRY_BYTES) && keeps[o].known == others[o].known && keeps[o].news == others[o].news && keeps[o].gen == others[o].gen, "another game's lost on the way");
		if (rand() % 2) continue;                                  /* or at once into something else */
		if (!(rand() % 3)) { on[0] = on[1] = false; clock_runs(40); clock_starts(); }   /* both are late, the clock crashes meanwhile */
		if (n) CHECK(!memcmp(SRAM, want, sizeof want), "lost while both were off");
		on[ON_PAD] = rand() % 3;
		on[ON_SERVER] = !on[ON_PAD] || rand() % 3;
		wifi = "CONNECTED";
		struct store old[PLACES];
		bool had = false;
		for (int p = 0; p < PLACES; p++) { old[p] = stores[p][G]; had |= on[p] && old[p].has; }
		clock_runs(150);
		CHECK(KNOWN && !NEWS, "not there after two minutes");
		if (n && (based || !had)) CHECK(!memcmp(SRAM, want, sizeof want), "what was driven is gone");
		if (n && !based && had) {
			CHECK((on[0] && old[0].has && !memcmp(SRAM, old[0].file, CARRY_BYTES)) || (on[1] && old[1].has && !memcmp(SRAM, old[1].file, CARRY_BYTES)), "written over for ones driven without it");
			kept_back++;
		}
		for (int p = 0; p < PLACES; p++) {
			if (!on[p]) { CHECK(!memcmp(&stores[p][G].file, old[p].file, CARRY_BYTES), "stored where nobody is"); continue; }
			if (keeps[G].any) CHECK(stores[p][G].has && !memcmp(SRAM, stores[p][G].file, CARRY_BYTES), "not on %s", place_name[p]);
			moved += !n && old[p].has && memcmp(old[p].file, stores[p][G].file, CARRY_BYTES);
		}
	}
	printf("best times: %d changes, %u times stored, %d power cuts, %d times the older ones kept, %d from the one to the other: ok\n", races, (unsigned)puts_n, cuts, kept_back, moved);
	return 0;
}
