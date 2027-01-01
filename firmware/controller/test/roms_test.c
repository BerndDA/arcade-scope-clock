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

/* files.h: here only a server */
bool files_any(void) { return settings.server[0]; }
bool files_ready(void) { return settings.server[0] && !strcmp(timesync_state(), "CONNECTED"); }
bool files_pad_new(void) { return false; }
const char *files_name(void) { return settings.server; }

/* ---- the server and the fetcher */
#define GAMES 12
static struct { char name[40]; uint8_t *data; uint32_t size, crc; bool there; } game[GAMES];
static char index_text[2000];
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
void fetch_start(const char *url, uint8_t *to, uint32_t max)
{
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
		src = (const uint8_t *)index_text;
		src_size = (uint32_t)strlen(index_text);
		CHECK(to == (uint8_t *)text && max < sizeof text, "the list goes elsewhere");
	} else {
		CHECK(!strncmp(url, "http://files/games/", 19), "%s", url);
		CHECK(lent && to >= lent && to + max <= lent + lent_size, "outside the lent memory");
		CHECK(!((uintptr_t)to & 7), "not aligned");
		for (int i = 0; i < GAMES; i++) if (game[i].there && game[i].crc == strtoul(url + 19, NULL, 16)) { src = game[i].data; src_size = game[i].size; }
	}
	will_fail = !src || src_size > max || (int)rnd(100) < trouble;
	if (!src) { src = (const uint8_t *)""; src_size = 0; }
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
enum fetch_state fetch_poll(void) { return fs; }
void fetch_stop(void) { fs = FETCH_IDLE; turns++; }
uint32_t fetch_size(void) { return src_size; }
const char *fetch_error(void) { return "the server hung up"; }

/* ---- a frame of the main loop; true: the file has come */
static bool frame(void)
{
	for (int k = 0; k < 20; k++) {
		now_us += 1000;
		net_time();
	}
	const bool come = roms_loaded();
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

#define ROOM 90000
static uint8_t mem[ROOM + 16] __attribute__((aligned(8)));
static void lend(uint32_t n) { memset(mem, 0x55, sizeof mem); lent = mem; lent_size = n; }
static void leave(void)
{
	roms_stop();
	CHECK(fs != FETCH_BUSY || dst == (uint8_t *)text, "it writes on after the scene");
	lent = NULL;
}

int main(void)
{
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
	lend(ROOM);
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
	lend(ROOM);
	roms_load(ROM_GAMEBOY, NULL, 4, mem, ROOM, true);
	CHECK(comes(200), "it doesn't come");
	whole(10);
	uint32_t n;
	CHECK(roms_file(&n) == mem + ((ROOM - 33333) & ~7), "not at the end");
	leave();

	/* too large, and one that isn't there */
	lend(ROOM);
	roms_load(ROM_GAMEBOY, "TOO LARGE", 0, mem, ROOM, false);
	CHECK(!comes(600), "too large, and it comes");
	roms_hint(s, sizeof s);
	CHECK(!strcmp(s, "TOO LARGE FOR THE CLOCK"), "%s", s);
	leave();
	lend(ROOM);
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
	lend(ROOM);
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

	/* everything at random */
	int loads = 0, come = 0;
	trouble = 15;
	for (int i = 0; i < 300000; i++) {
		if (!rnd(200)) {
			if (lent) leave();
			lend(ROOM);
			const enum rom_kind k = rnd(ROM_FIRMWARE);      /* those the boot loader fetches */
			const int c = roms_count(k);
			roms_load(k, NULL, c ? (int)rnd((uint32_t)c) : 0, mem, ROOM, rnd(2));
			loads++;
		} else if (!rnd(700) && lent) leave();
		if (!rnd(300)) roms_look_again();
		if (!rnd(3000)) roms_forget();
		if (!rnd(2000)) wifi = strcmp(wifi, "CONNECTED") ? "CONNECTED" : "RETRY";
		if (!rnd(2000)) { game[3 + rnd(9)].there ^= 1; make_index(); }
		if (!rnd(400) && fs == FETCH_BUSY) fetch_stop();     /* somebody else takes the fetcher */
		if (frame()) {
			come++;
			char full[40];
			snprintf(full, sizeof full, "%s%s", prefix[want.kind], list[getting].name);
			if (list[getting].kind == want.kind && game_of(full) >= 0) whole(game_of(full));
		}
		if (!lent) for (int k = 0; k < 8; k++) CHECK(state == OFF, "it still loads");
	}
	CHECK(come > loads / 4, "only %d of %d came", come, loads);
	printf("roms_test: ok (%d of %d games came with a bad network, %d fetches)\n", come, loads, fetches);
	return 0;
}
