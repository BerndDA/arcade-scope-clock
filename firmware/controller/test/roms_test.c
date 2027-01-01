/* roms.c, the games from the server, on a simulated network: slow, failing, damaged files, another user of the fetcher,
 * the list changed while it is used, the scene left at any moment. What is loaded has to be whole and the one asked
 * for; nothing may come into the shared RAM after roms_stop() */
#include "../src/system/roms.c"
#include "../src/system/settings.h"

#include <stdlib.h>

#define CHECK(c, ...) do { if (!(c)) { printf("roms_test: line %d: ", __LINE__); printf(__VA_ARGS__); printf(" (%.2f s)\n", (double)now_us / 1e6); exit(1); } } while (0)

struct settings settings;
static uint64_t now_us = 1000;
uint64_t time_us_64(void) { return now_us; }
static uint32_t seed = 1;
uint32_t get_rand_32(void) { seed ^= seed << 13; seed ^= seed >> 17; return seed ^= seed << 5; }
static uint32_t rnd(uint32_t n) { return get_rand_32() % n; }
static const char *wifi = "CONNECTED";
const char *timesync_state(void) { return wifi; }

/* ---- the stick: what the session and the modes' RAM are for it (keep.h, mode.h) */
#include "../src/system/spare.h"
#define ROOM 90000
static uint8_t mem[ROOM + 16] __attribute__((aligned(8)));
#define PART_A 20000                    /* the scene's variables: with values, then zeros; the file's place behind them */
#define PART_B 47000
static uint8_t shared[PART_B + ROOM] __attribute__((aligned(8)));
static uint8_t values[PART_A];
static struct mode_ram_part part = {1, shared, values, shared + PART_A, shared + PART_B};
static bool wired, gone, session, in_mode, no_session;
static uint64_t session_at;
static uint8_t *stick_mem;
static int sessions;
bool keep_expected(void) { return wired && !gone; }
bool keep_ready(void) { return session && !gone && now_us - session_at > 3000000; }
void keep_again(void) { gone = false; }
const struct mode *mode_now(void) { return in_mode ? (const struct mode *)&part : NULL; }
uint8_t *mode_ram_spare(const uint8_t *at, uint32_t size, uint32_t n) { return spare_find(shared, shared + PART_B, shared + sizeof shared, at, size, n); }
void mode_ram_again(uint8_t *from, uint32_t n) { spare_again(&part, 1, 1, from, n); }
bool stick_memory(uint8_t *at, uint32_t n) { (void)n; stick_mem = at; return true; }
uint8_t *mode_ram_list(void) { return NULL; }
static enum files_from last_from;
enum files_from files_from(void) { return last_from; }

/* files.h: a server, no pad */
bool files_any(void) { return settings.server[0]; }
bool files_ready(void) { return settings.server[0] && !strcmp(timesync_state(), "CONNECTED"); }
bool files_pad_new(void) { return false; }
const char *files_name(void) { return settings.server; }

/* ---- the server and the fetcher */
#define GAMES 12
static struct { char name[40]; uint8_t *data; uint32_t size, crc; bool there; } game[GAMES];
static char index_text[2000];
static char stick_text[2000];           /* the stick's list; "": it has none */
static bool plugged = true, at_stick;
static uint8_t stick_dirt;
static int trouble, fetches;
#define STATIONS "#EXTM3U\nhttp://a.de/\n"
static bool radio_there = true;
static int radio_asks, radio_came;
void radio_stations(const char *m3u) { CHECK(!strcmp(m3u, STATIONS), "the stations: %s", m3u); radio_came++; }
static enum fetch_state fs;
static uint32_t turns, src_size, src_got;
static const uint8_t *src;
static uint8_t *dst;
static uint64_t next_at;
static bool will_fail, will_damage;
static uint8_t *lent;                   /* the scene's memory, while it is lent */
static uint32_t lent_size;

static int count_there(void)
{
	int c = 0;
	for (int i = 0; i < GAMES; i++) c += game[i].there;
	return c;
}
static void make_index(void)
{
	int n = sprintf(index_text, "SCOPE1 %d\n", count_there());
	for (int i = 0; i < GAMES; i++) if (game[i].there) n += sprintf(index_text + n, "%u %08x %s\n", game[i].size, game[i].crc, game[i].name);
}
uint32_t fetch_turn(void) { return turns; }
static void mess(void)                 /* its ring, all the time */
{
	if (!at_stick || !stick_mem || fs != FETCH_BUSY) return;
	CHECK(stick_mem + STICK_MEM <= shared + sizeof shared && !((uintptr_t)stick_mem & 7), "the stick's memory");
	memset(stick_mem, ++stick_dirt, STICK_MEM);
}
void fetch_start(const char *url, uint8_t *to, uint32_t max)
{
	static char u[96];
	at_stick = !strncmp(url, "http://stick/", 13);
	last_from = at_stick ? FROM_STICK : FROM_SERVER;
	if (at_stick) {
		CHECK(keep_ready(), "the stick without a session");
		CHECK(!in_mode == !stick_mem, "the stick's memory in the scene's");
		snprintf(u, sizeof u, "http://files/%s", url + 13);
		url = u;
	}
	const bool nobody = !at_stick && (!settings.server[0] || strcmp(wifi, "CONNECTED"));
	turns++;
	fetches++;
	src = NULL;
	dst = to;
	src_got = 0;
	if (!strcmp(url, "http://files/radio.txt")) {
		CHECK(to == (uint8_t *)text && max < sizeof text, "the stations go elsewhere");
		src = radio_there ? (const uint8_t *)STATIONS : NULL;
		src_size = sizeof STATIONS - 1;
		radio_asks++;
	} else if (!strcmp(url, "http://files/games.txt")) {
		const char *const l = at_stick ? stick_text : index_text;
		src = *l ? (const uint8_t *)l : NULL;
		src_size = (uint32_t)strlen(l);
		CHECK(to == (uint8_t *)text && max < sizeof text, "the list goes elsewhere");
	} else {
		CHECK(!strncmp(url, "http://files/games/", 19), "%s", url);
		CHECK(lent && to >= lent && to + max <= lent + lent_size, "outside the lent memory");
		CHECK(!((uintptr_t)to & 7), "not aligned");
		for (int i = 0; i < GAMES; i++) if (game[i].there && game[i].crc == strtoul(url + 19, NULL, 16)) { src = game[i].data; src_size = game[i].size; }
	}
	will_fail = !src || src_size > max || (int)rnd(100) < trouble;
	if (!src) { src = (const uint8_t *)""; src_size = 0; }
	if ((at_stick && !plugged) || nobody) will_fail = true;
	will_damage = !will_fail && dst != (uint8_t *)text && (int)rnd(100) < trouble;
	fs = FETCH_BUSY;
	next_at = now_us + 20000 + rnd(200000);
}
static void net_time(void)
{
	while (fs == FETCH_BUSY && now_us >= next_at) {
		const uint32_t n = 1460 < src_size - src_got ? 1460 : src_size - src_got;
		if (!will_fail || src_got < src_size / 2) memcpy(dst + src_got, src + src_got, n);
		src_got += n;
		next_at += 1000 + rnd(6000);
		if (will_fail && src_got >= src_size / 2) fs = FETCH_FAILED;
		else if (src_got == src_size) {
			if (will_damage) dst[src_size / 2] ^= 1;
			fs = FETCH_DONE;
		}
	}
}
enum fetch_state fetch_poll(void)
{
	if (fs == FETCH_FAILED && at_stick && !plugged) gone = true;
	return fs;
}
void fetch_stop(void) { fs = FETCH_IDLE; turns++; }
void keep_leave(void)
{
	if (!session) return;
	session = false;
	if (at_stick && fs == FETCH_BUSY) fs = FETCH_FAILED;
	stick_mem = NULL;
}
uint32_t fetch_size(void) { return src_size; }
const char *fetch_error(void) { return "the server hung up"; }

/* ---- a frame of the main loop; true: the file has come */
static bool frame(void)
{
	for (int k = 0; k < 20; k++) {
		now_us += 1000;
		net_time();
		mess();
	}
	const bool come = roms_loaded();
	/* as main.c and keep.c: a session when it is wanted and may be */
	const bool wants = !no_session && roms_wants_stick() && (!in_mode || roms_waits());
	if (come) {}    /* (the scene takes it first, and may ask for another) */
	else if (session && (!wants || gone)) keep_leave();
	else if (!session && wants && keep_expected()) { session = true; session_at = now_us; sessions++; }
	roms_poll();
	return come;
}
static bool comes(int frames) { while (frames--) if (frame()) return true; return false; }

static int game_of(const char *name) { for (int i = 0; i < GAMES; i++) if (game[i].there && !strcmp(game[i].name, name)) return i; return -1; }
static void whole(int g)
{
	uint32_t n;
	const uint8_t *p = roms_file(&n);
	CHECK(p && n == game[g].size && !memcmp(p, game[g].data, n), "%s isn't whole", game[g].name);
}

static void lend_mem(uint32_t n) { memset(mem, 0x55, sizeof mem); lent = mem; lent_size = n; }
/* A scene with its file behind its parts, and what it must find there when it runs */
static void scene(void)
{
	memcpy(shared, values, PART_A);
	memset(shared + PART_A, 0, sizeof shared - PART_A);
	lent = shared + PART_B;
	lent_size = ROOM;
	in_mode = true;
}
static void fresh(void)
{
	CHECK(!memcmp(shared, values, PART_A), "the scene's values");
	for (int i = PART_A; i < PART_B; i++) CHECK(!shared[i], "the scene's zeros");
}
static void leave(void)
{
	keep_leave();
	roms_stop();
	in_mode = false;
	spare = NULL;
	CHECK(fs != FETCH_BUSY || dst == (uint8_t *)text, "it writes on after the scene");
	lent = NULL;
}

int main(int argc, char **argv)
{
	if (argc > 1) seed = (uint32_t)atoi(argv[1]);
	static const char *const names[GAMES] = {"vectrex/MINE STORM", "c64/BOULDER", "c64/GIANA", "gameboy/A", "gameboy/B GAME",
	                                         "gameboy/A NAME OF 23 LETTERS XY", "vectrex/CLEAN SWEEP", "vectrex/RIP-OFF", "other/KIND", "gameboy/TOO LARGE", "gameboy/ODD", "c64/THRUST"};
	for (int i = 0; i < GAMES; i++) {
		strcpy(game[i].name, names[i]);
		game[i].size = i == 9 ? ROOM + 1 : i == 10 ? 33333 : 4096 * (1 + rnd(20));
		game[i].data = malloc(game[i].size);
		for (uint32_t k = 0; k < game[i].size; k++) game[i].data[k] = (uint8_t)get_rand_32();
		game[i].crc = crc32(game[i].data, game[i].size);
		game[i].there = i != 11;
	}
	CHECK(crc32("123456789", 9) == 0xCBF43926, "the crc32");
	make_index();
	char s[48];

	/* no server, no Wi-Fi */
	lend_mem(ROOM);
	roms_load(ROM_C64, "GIANA", 0, mem, ROOM, false);
	CHECK(!comes(500) && !fetches, "from where?");
	roms_hint(s, sizeof s);
	CHECK(!strcmp(s, "NO SERVER: @SERVER") && !strcmp(roms_label(ROM_GAMEBOY), "NO SERVER"), "%s", s);
	strcpy(settings.server, "mac:8766");
	wifi = "OFF";
	CHECK(!comes(100) && !strcmp(roms_label(ROM_GAMEBOY), "NOT LOADED"), "without Wi-Fi");
	roms_hint(s, sizeof s);
	CHECK(!strcmp(s, "NO WI-FI: @WIFI"), "%s", s);
	wifi = "CONNECTED";
	CHECK(comes(200), "it doesn't come");        /* the scene was first, the list after it */
	whole(2);
	leave();

	/* the list */
	CHECK(roms_known() && roms_count(ROM_C64) == 2 && roms_count(ROM_VECTREX) == 3 && roms_count(ROM_GAMEBOY) == 5, "the list");
	CHECK(!strcmp(roms_name(ROM_VECTREX, 0), "MINE STORM") && !strcmp(roms_name(ROM_VECTREX, 2), "RIP-OFF") && !*roms_name(ROM_VECTREX, 3) && !*roms_name(ROM_C64, -1), "names");
	CHECK(!strcmp(roms_name(ROM_GAMEBOY, 2), "A NAME OF 23 LETTERS XY"), "a long name");
	CHECK(roms_there(ROM_C64, "GIANA") && !roms_there(ROM_C64, "THRUST"), "there");
	roms_step(ROM_VECTREX, -1);
	CHECK(!strcmp(roms_label(ROM_VECTREX), "RIP-OFF"), "a step back: %s", roms_label(ROM_VECTREX));
	roms_step(ROM_VECTREX, 1);
	CHECK(roms_chosen(ROM_VECTREX) == 0, "a step on");

	/* the radio's stations, once after each list */
	comes(100);
	CHECK(radio_asks == 1 && radio_came == 1 && roms_radio_asked(), "the stations: %d asked, %d came", radio_asks, radio_came);
	radio_there = false;
	roms_look_again();
	comes(200);
	CHECK(radio_asks == 2 && radio_came == 1 && roms_radio_asked() && roms_reached(), "no stations there");
	radio_there = true;

	/* at the end of the memory, 8-byte aligned */
	lend_mem(ROOM);
	roms_load(ROM_GAMEBOY, NULL, 4, mem, ROOM, true);
	CHECK(comes(200), "it doesn't come");
	whole(10);
	uint32_t n;
	CHECK(roms_file(&n) == mem + ((ROOM - 33333) & ~7), "not at the end");
	leave();

	/* too large, and one that isn't there */
	lend_mem(ROOM);
	roms_load(ROM_GAMEBOY, "TOO LARGE", 0, mem, ROOM, false);
	CHECK(!comes(600), "too large, and it comes");
	roms_hint(s, sizeof s);
	CHECK(!strcmp(s, "TOO LARGE FOR THE CLOCK"), "%s", s);
	leave();
	lend_mem(ROOM);
	roms_load(ROM_C64, "THRUST", 0, mem, ROOM, false);
	CHECK(!comes(200), "from where?");
	roms_hint(s, sizeof s);
	CHECK(!strcmp(s, "NOT ON THE SERVER"), "%s", s);
	game[11].there = true;                       /* make serve again: the clock finds it by itself */
	make_index();
	CHECK(comes(600), "it doesn't look again");
	whole(11);
	leave();

	/* a changed file has another address: the old one is gone */
	game[2].data[5] ^= 1;
	game[2].crc = crc32(game[2].data, game[2].size);
	make_index();
	lend_mem(ROOM);
	roms_load(ROM_C64, "GIANA", 0, mem, ROOM, false);
	CHECK(comes(600), "the changed one doesn't come");
	whole(2);
	leave();

	/* the menu's choice stays when the list changes under it; a broken list doesn't replace it */
	roms_choose(ROM_GAMEBOY, 4);
	game[3].there = false;
	make_index();
	roms_look_again();
	comes(100);
	CHECK(roms_count(ROM_GAMEBOY) == 4 && !strcmp(roms_label(ROM_GAMEBOY), "ODD"), "%s", roms_label(ROM_GAMEBOY));
	strcpy(index_text, "<html>");
	roms_look_again();
	comes(100);
	CHECK(roms_count(ROM_GAMEBOY) == 4, "a list from nowhere");
	game[10].there = false;
	make_index();
	roms_look_again();
	comes(100);
	CHECK(!strcmp(roms_label(ROM_GAMEBOY), "B GAME"), "%s", roms_label(ROM_GAMEBOY));

	/* idle, a dead server isn't asked all the time */
	roms_forget();
	trouble = 100;
	int was = fetches;
	comes(50 * 120);
	CHECK(fetches - was <= 5 && !roms_known(), "%d fetches in two minutes", fetches - was);

	/* the programs for the boot loader: only whether they are there */
	trouble = 0;
	char games[sizeof index_text];
	strcpy(games, strchr(index_text, '\n') + 1);
	snprintf(index_text, sizeof index_text, "SCOPE1 %d\n3818664 0badcafe firmware/DOOM %064d\n5000 0badcaf0 firmware/JACK %064d JACK IN THE DARK\n5000 0badcaf1 firmware/CLOCKWRK %064d TWELVE LETTERS AND MORE\n%s", count_there() + 3, 7, 8, 9, games);
	roms_look_again();
	comes(3000);
	CHECK(roms_known() && roms_firmware("DOOM") && !roms_firmware("DOO") && !roms_firmware("CLOCK"), "the programs");
	uint32_t size, crc;
	CHECK(roms_program("JACK", &size, &crc) && size == 5000 && crc == 0x0badcaf0 && !strcmp(roms_title("JACK"), "JACK IN THE DARK"), "%s", roms_title("JACK"));
	CHECK(!*roms_title("DOOM") && !*roms_title("KART") && !strcmp(roms_name(ROM_FIRMWARE, 0), "DOOM") && roms_count(ROM_FIRMWARE) == 3, "%s", roms_title("DOOM"));
	CHECK(!strcmp(roms_title("CLOCKWRK"), "TWELVE LETTERS"), "%s", roms_title("CLOCKWRK"));     /* what there is room for */
	make_index();
	roms_look_again();
	comes(3000);
	CHECK(roms_known() && !roms_firmware("DOOM"), "the program is gone");

	/* the server goes away, and the Wi-Fi: the list stays, but it can't be reached */
	CHECK(roms_reached(), "it answers");
	trouble = 100;
	roms_look_again();
	comes(3000);
	CHECK(roms_known() && !roms_reached(), "it went away");
	trouble = 0;
	comes(3000);
	CHECK(roms_reached(), "it is back");
	wifi = "RETRY";
	CHECK(!roms_reached(), "no Wi-Fi");
	wifi = "CONNECTED";

	/* ---- the stick: its list first, without any server */
	for (int i = 0; i < PART_A; i++) values[i] = (uint8_t)rnd(256);
	strcpy(stick_text, index_text);
	strcpy(settings.server, "");
	wifi = "OFF";
	wired = true;
	roms_forget();
	CHECK(roms_may_come() && !roms_from_stick(), "may it come?");
	radio_asks = radio_came = 0;
	comes(300);
	CHECK(roms_known() && roms_from_stick() && roms_reached() && radio_came == 1 && !session, "its list");
	was = fetches;
	roms_look_again();
	comes(3000);
	CHECK(fetches == was && !session, "it asks again and again");
	for (int k = 0; k < 2; k++) {           /* the file at the start of its place, at its end */
		sessions = 0;
		scene();
		roms_load(ROM_GAMEBOY, NULL, 1, lent, lent_size, k);
		CHECK(comes(300), "no file from the stick");
		uint32_t m;
		const uint8_t *const f = roms_file(&m);
		CHECK(f && crc32(f, m) == list[getting].crc && sessions == 1, "not whole");
		CHECK(session, "no second file in the same session");
		fresh();
		roms_all_here();
		CHECK(!session, "the SID isn't back");
		leave();
	}
	/* as large as its place: the stick's memory among the scene's variables */
	scene();
	lent_size = game[2].size;
	roms_load(ROM_C64, "GIANA", 0, lent, lent_size, false);
	CHECK(comes(300), "GIANA from the stick");
	whole(2);
	fresh();
	leave();
	/* pulled out: no file; back again: with the next scene */
	plugged = false;
	scene();
	roms_load(ROM_C64, "GIANA", 0, lent, lent_size, false);
	CHECK(!comes(2000) && !session, "from where?");
	leave();
	plugged = true;
	scene();
	roms_load(ROM_C64, "GIANA", 0, lent, lent_size, false);
	CHECK(comes(1000), "it isn't back");
	whole(2);
	leave();
	/* pulled out with a server there: from that, without waiting for the stick every time */
	plugged = false;
	strcpy(settings.server, "mac:8766");
	wifi = "CONNECTED";
	scene();
	roms_load(ROM_C64, "GIANA", 0, lent, lent_size, false);
	CHECK(comes(1000), "not from the server either");
	whole(2);
	CHECK(!roms_from_stick() && roms_reached(), "the server's list");
	leave();
	/* a stick without a list: the server's */
	plugged = true;
	stick_text[0] = 0;
	roms_forget();
	comes(300);
	CHECK(roms_known() && !roms_from_stick(), "a stick without games");
	/* nobody lets it at the stick: the server's list after a while, and the stick's when there is a session for something else */
	strcpy(stick_text, index_text);
	no_session = true;
	roms_forget();
	comes(500);
	CHECK(!roms_known(), "it doesn't wait for the stick");
	comes(1000);
	CHECK(roms_known() && !roms_from_stick(), "it waits for the stick forever");
	session = true;
	session_at = 0;
	for (int i = 0; i < 300 && !roms_from_stick(); i++) { for (int k = 0; k < 20; k++) { now_us += 1000; net_time(); } roms_poll(); }
	CHECK(roms_from_stick(), "not the stick's list after all");
	keep_leave();
	no_session = false;

	/* everything at random */
	int loads = 0, come = 0, sticks = 0;
	trouble = 15;
	for (int i = 0; i < 600000; i++) {
		if (!rnd(wired ? 800 : 200)) {
			if (lent) leave();
			if (wired) scene();
			else lend_mem(ROOM);
			const enum rom_kind k = rnd(ROM_FIRMWARE);      /* those the boot loader fetches */
			const int c = roms_count(k);
			roms_load(k, NULL, c ? (int)rnd((uint32_t)c) : 0, lent, ROOM, rnd(2));
			loads++;
		} else if (!rnd(wired ? 2500 : 700) && lent) leave();
		if (!rnd(300)) roms_look_again();
		if (!rnd(3000)) roms_forget();
		if (!rnd(2000)) wifi = strcmp(wifi, "CONNECTED") ? "CONNECTED" : "RETRY";
		if (!rnd(2000)) { game[3 + rnd(9)].there ^= 1; make_index(); }
		if (!rnd(400) && fs == FETCH_BUSY) fetch_stop();     /* somebody else takes the fetcher */
		if (!rnd(4000)) plugged = !plugged;
		if (!rnd(20000)) { leave(); wired = !wired; }
		if (!rnd(3000)) strcpy(stick_text, index_text);
		if (!rnd(1500)) keep_leave();
		if (frame()) {
			come++;
			sticks += last_from == FROM_STICK;
			if (in_mode) fresh();
			uint32_t m;
			const uint8_t *const f = roms_file(&m);
			CHECK(f && crc32(f, m) == list[getting].crc, "not what the list says");
			if (rnd(2)) roms_all_here();
			char full[40];
			snprintf(full, sizeof full, "%s%s", prefix[want.kind], list[getting].name);
			if (last_from == FROM_SERVER && list[getting].kind == want.kind && game_of(full) >= 0) whole(game_of(full));
		}
		if (!lent) for (int k = 0; k < 8; k++) CHECK(state == OFF, "it still loads");
	}
	CHECK(come > loads / 4, "only %d of %d came", come, loads);
	CHECK(sticks > 30, "only %d of %d from the stick", sticks, come);
	printf("roms_test: ok (%d of %d games came with a bad network and a stick that comes and goes, %d from that, %d fetches)\n", come, loads, sticks, fetches);
	return 0;
}
