/* SID TUNES from the server (@server): tunes.c and the C64 as they are, the network simulated: slow, failing, tunes of
 * all sizes, and somebody at the buttons. What plays has to be whole and the one chosen; nothing may come into the
 * shared RAM once the scene is left. */
#define MODE_VAR(part)
#include "../src/sound/tunes.c"

#define CHECK(c, ...) do { if (!(c)) { printf("tunes_test: line %d: ", __LINE__); printf(__VA_ARGS__); printf(" (%.2f s)\n", (double)now_us / 1e6); exit(1); } } while (0)

struct settings settings;
static uint64_t now_us = 1000;
static uint32_t seed = 1;
uint64_t time_us_64(void) { return now_us; }
uint32_t get_rand_32(void) { seed ^= seed << 13; seed ^= seed >> 17; return seed ^= seed << 5; }
static uint32_t rnd(uint32_t n) { return get_rand_32() % n; }

/* ---- the rest of the clock */
static const char *wifi = "CONNECTED";
const char *timesync_state(void) { return wifi; }
const struct mode *mode_now(void) { return NULL; }
void mode_ram(unsigned parts)
{
	(void)parts;
	memset(list, 0x55, sizeof list);
	memset(arena, 0x55, sizeof arena);
}
bool sid_bus_queue(uint32_t due, uint8_t reg, uint8_t val) { (void)due; (void)reg; (void)val; return true; }
void sid_bus_flush(void) {}
void sid_bus_fade(void) {}
void sid_bus_model(bool m) { (void)m; }
void viewer_sid(uint32_t due, uint8_t reg, uint8_t val, uint32_t hz) { (void)due; (void)reg; (void)val; (void)hz; }
void viewer_sid_reset(void) {}
void pad_card_begin(void) {}
void pad_card_line(char tag, const char *fmt, ...) { (void)tag; (void)fmt; }
void pad_card_send(void) {}
void pad_picture_later(uint32_t ms) { (void)ms; }
void pad_picture_none(void) {}
static struct scope_sound shown;
void scope_scene_sound(struct scope_dl *dl, const struct scope_sound *s, float dt) { (void)dl; (void)dt; shown = *s; }
int store_count(const char *kind) { (void)kind; return 0; }
const struct store_file *store_nth(const char *kind, int i) { (void)kind; (void)i; return NULL; }
const uint8_t *store_data(const struct store_file *f) { (void)f; return NULL; }
const char *store_label(const struct store_file *f) { (void)f; return ""; }
uint32_t store_crc(uint32_t c, const void *data, uint32_t n)
{
	const uint8_t *p = data;
	for (c = ~c; n--; ) {
		c ^= *p++;
		for (int k = 0; k < 8; k++) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0);
	}
	return ~c;
}

/* ---- the server */
#define FILES 40
static uint8_t *files[FILES];
static uint32_t sizes[FILES], crcs[FILES];
static char index_text[4000];
static int trouble;              /* in 100 fetches */

static const uint8_t *src;
static uint8_t *dst;
static uint32_t src_size, src_got;
static enum fetch_state fs;
static uint64_t next_at;
static bool will_fail, will_damage;
static int fetches;
void fetch_start(const char *url, uint8_t *to, uint32_t max)
{
	CHECK(!strncmp(url, "http://mac:8766/tunes", 21), "%s", url);
	CHECK(to >= arena && to + max <= arena + sizeof arena, "a fetch outside the arena");
	CHECK(!playing || to + max <= file || to >= file + file_size, "a fetch over the tune that plays");
	fetches++;
	src = NULL;
	dst = to;
	src_got = 0;
	if (!strcmp(url + 21, ".txt")) {
		src = (const uint8_t *)index_text;
		src_size = (uint32_t)strlen(index_text);
	} else {
		for (int i = 0; i < FILES; i++)
			if (crcs[i] == strtoul(url + 22, NULL, 16)) { src = files[i]; src_size = sizes[i]; }
	}
	CHECK(src, "no such file: %s", url);
	CHECK(src_size <= max, "no room for it");
	fs = FETCH_BUSY;
	will_fail = (int)rnd(100) < trouble;
	will_damage = !will_fail && src != (const uint8_t *)index_text && (int)rnd(100) < trouble;
	next_at = now_us + 20000 + rnd(200000);
}
/* As lwIP: at any time, not only when asked */
static void net_time(void)
{
	while (fs == FETCH_BUSY && now_us >= next_at) {
		uint32_t n = 1460 < src_size - src_got ? 1460 : src_size - src_got;
		memcpy(dst + src_got, src + src_got, n);
		src_got += n;
		next_at += 1000 + rnd(6000);
		if (will_fail && src_got > src_size / 2) fs = FETCH_FAILED;
		else if (src_got == src_size) {
			if (will_damage) dst[src_size / 2] ^= 1;
			fs = FETCH_DONE;
		}
	}
}
enum fetch_state fetch_poll(void) { return fs; }
void fetch_stop(void) { fs = FETCH_IDLE; }
uint32_t fetch_got(void) { return src_got; }
uint32_t fetch_size(void) { return src_size; }
const char *fetch_error(void) { return "the server hung up"; }

/* A tune that only returns, of any length */
static void make(int i, uint32_t size)
{
	uint8_t *f = files[i] = malloc(size);
	for (uint32_t k = 0; k < size; k++) f[k] = (uint8_t)get_rand_32();
	memset(f, 0, 0x7C);
	memcpy(f, "PSID\0\2\0\x7C\x04\0\x04\0\x04\0\0\3\0\1", 18);   /* loads, starts and plays at $0400; 3 songs */
	snprintf((char *)f + 0x16, 32, "TUNE %d", i);
	f[0x7C] = 0x60;   /* RTS */
	sizes[i] = size;
	crcs[i] = store_crc(0, f, size);
}

static void frame(struct scope_input in)
{
	for (int k = 0; k < 20; k++) {
		now_us += 1000;
		net_time();
	}
	tunes_update(in);
	tunes_draw(NULL, 0.02f);
	if (!playing) return;
	const int t = order[cur];
	char name[33];
	snprintf(name, sizeof name, "TUNE %d", t);
	CHECK(!strcmp(tune.name, name), "%s plays, not %s", tune.name, name);
	CHECK(file_size == sizes[t] && !memcmp(file, files[t], sizes[t]), "%s isn't whole", name);
}

static bool until_plays(int frames)
{
	while (frames-- && !playing) frame((struct scope_input){0});
	return playing;
}

int main(void)
{
	int n = snprintf(index_text, sizeof index_text, "SCOPE1 %d\n", FILES + 1);
	n += snprintf(index_text + n, sizeof index_text - (size_t)n, "99999 12345678 too large.sid\n");
	for (int i = 0; i < FILES; i++) {
		make(i, i == 0 ? 0xFC7D : i == 1 ? 0xFC00 : i % 4 == 0 ? 20000 + rnd(30000) : 500 + rnd(9000));
		n += snprintf(index_text + n, sizeof index_text - (size_t)n, "%u %08x Tune %d.sid\n", sizes[i], crcs[i], i);
	}
	strcpy(settings.server, "mac:8766");

	/* without trouble: the next one is there, so it plays in the frame of the press, unless the two are too large together */
	tunes_enter();
	CHECK(until_plays(100), "nothing plays");
	CHECK(ntunes == FILES, "%d tunes", ntunes);
	int waited = 0;
	for (int i = 0; i < 2 * FILES; i++) {
		for (int k = 0; k < 100; k++) frame((struct scope_input){0});
		const bool fits = file_size + sizes[order[(cur + 1) % ntunes]] <= ARENA;
		frame((struct scope_input){.right = true});
		CHECK(playing == fits, "the next tune %s", fits ? "isn't there" : "is there already?");
		waited += !fits;
		CHECK(until_plays(100), "the next doesn't come");
		frame((struct scope_input){0});
		frame((struct scope_input){.fire = true});
		CHECK(playing && cur_song == 2, "the next song: %d", cur_song);
	}

	/* random presses, a bad network, the scene left at any moment */
	trouble = 10;
	int played = 0, lost = 0;
	for (int i = 0; i < 150000; i++) {
		struct scope_input in = {0};
		const uint32_t r = rnd(60);
		if (r == 0) in.left = true;
		else if (r <= 2) in.right = true;
		else if (r == 3) in.fire = true;
		if (!rnd(2000)) wifi = strcmp(wifi, "CONNECTED") ? "CONNECTED" : "RETRY";
		if (!rnd(1500)) {
			tunes_leave();
			CHECK(fs != FETCH_BUSY, "it writes on after the scene");
			tunes_enter();
		}
		frame(in);
		played += playing;
		lost += net == RETRY;
	}
	trouble = 0;
	wifi = "CONNECTED";
	CHECK(until_plays(1000), "it doesn't come back");

	/* no Wi-Fi, and lists that are none */
	tunes_leave();
	wifi = "OFF";
	tunes_enter();
	frame((struct scope_input){0});
	CHECK(!shown.on && !strcmp(shown.hint, "NO WI-FI: @WIFI"), "%s", shown.hint);
	wifi = "CONNECTED";
	static const char *const odd[] = {"", "<html>\n", "SCOPE1 1\nx\n", "SCOPE1 1\n500 12 short\n", "SCOPE1 0\n", "SCOPE1 1\n500"};
	for (unsigned i = 0; i < sizeof odd / sizeof *odd; i++) {
		tunes_leave();
		strcpy(index_text, odd[i]);
		tunes_enter();
		for (int k = 0; k < 40; k++) frame((struct scope_input){.right = k & 1});
		CHECK(net == RETRY && !playing, "list %u: %d", i, net);
	}
	tunes_leave();
	settings.server[0] = 0;
	tunes_enter();
	frame((struct scope_input){.right = true});
	CHECK(!shown.on && !strcmp(shown.hint, "NO TUNES: @SERVER"), "%s", shown.hint);
	printf("tunes_test: ok (%d fetches; %d of %d next tunes too large to wait beside; with a bad network it played %d %%, waited for a new try %d %%)\n",
	       fetches, waited, 2 * FILES, played / 1500, lost / 1500);
	return 0;
}
