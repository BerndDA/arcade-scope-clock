/* SNES TUNES from the scene to the sound: snes_tunes.c and sid_bus.c as they are, simulated hardware (fake/), and a
 * SIDKick as far as we know it: its own firmware's restarts, the loader, our SNES firmware (common/snes).
 * `snes_test ALBUM [ALBUM]` */
#define SID_KICK
#define SID_BUS_PARALLEL        /* its pins are the easiest to read; the rest is the same */
#include "../src/sound/sid_bus.c"
#define stats scene_stats
#include "../src/scenes/snes_tunes.c"

#include <math.h>
#include <stdlib.h>

#include "fetch.h"
#include "schip.h"
#include "timesync.h"

struct settings settings;
#define CHECK(c, ...) do { if (!(c)) { printf("snes_test: %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf(" (%.3f s)\n", (double)fake_us / 1e6); exit(1); } } while (0)

/* ---- the SIDKick */
static enum { SIDS, STARTS_SID, LOADER, STARTS_SNES, SNES } kickp;
static uint64_t since;
static uint8_t sid[32], chip_ram[0x10000];
static bool dac;
static uint64_t config_us;
static uint32_t word, junk;
static struct schip chip;
static struct slink_rx rx;
static uint64_t heard_from;             /* samples made */
static int16_t *rec;
static uint32_t rec_n, rec_max;

static void kick_time(void)
{
	if (kickp == LOADER && fake_us > since + 60000) { kickp = STARTS_SID; since = fake_us; }
	if (kickp == STARTS_SID && fake_us - since > 380000) { kickp = SIDS; memset(sid, 0, sizeof sid); dac = false; config_us = 0; }
	if (kickp == STARTS_SNES && fake_us - since > 60000) {
		kickp = SNES;
		schip_reset(&chip, chip_ram);
		slink_listen(&rx, &chip);
		heard_from = fake_us * 32 / 1000;
	}
	if (kickp != SNES) return;
	for (uint64_t to = fake_us * 32 / 1000; heard_from < to; heard_from++) {
		int16_t s[2];
		schip_run(&chip, s, 1);
		if (rec && rec_n < rec_max) { rec[2 * rec_n] = s[0]; rec[2 * rec_n++ + 1] = s[1]; }
	}
}
static void reboot(void) { kickp = LOADER; since = fake_us + 3000; word = 0; }
static void kick_hears(uint8_t adr, uint8_t val)
{
	kick_time();
	switch (kickp) {
	case LOADER: if (fake_us >= since && slink_word(&word, adr, val)) { kickp = STARTS_SNES; since = fake_us; } break;
	case SNES: if (slink_heard(&rx, adr, val) == SLINK_TO_SID) reboot(); break;
	case SIDS:
		if (adr == 0x1F && val == 0xFF) config_us = fake_us;
		else if (adr == 0x1F && val == 0xFB && config_us && fake_us - config_us < 25000) reboot();
		else if (adr == 0x1F && val == 0xFC) dac = true;
		else if (adr == 0x1F && val == 0xF9 && dac) { kickp = STARTS_SID; since = fake_us; }
		else if (adr < 0x19) sid[adr] = val;
		break;
	default: junk++;
	}
}

/* ---- the Pico */
uint64_t fake_us = 1000;
static uint32_t cycles, pins;
static void (*alarm_f)(uint);
static uint64_t alarm_at;
static int locked;
uint64_t time_us_64(void) { return fake_us; }
void busy_wait_at_least_cycles(uint32_t n) { cycles += n; fake_us += cycles / 150; cycles %= 150; }
void busy_wait_us(uint64_t us) { fake_us += us; }
void gpio_put_masked(uint32_t mask, uint32_t v) { pins = (pins & ~mask) | v; }
void gpio_put(uint pin, bool v)
{
	if (pin != 21 || v) return;
	uint8_t a = 0, d = 0;
	for (int i = 0; i < 5; i++) a |= (uint8_t)((pins >> PIN_A[i] & 1) << i);
	for (int i = 0; i < 8; i++) d |= (uint8_t)((pins >> PIN_D[i] & 1) << i);
	kick_hears(a, d);
}
uint32_t spin_lock_blocking(spin_lock_t *l) { (void)l; CHECK(!locked, "locked twice"); locked = 1; return 0; }
void spin_unlock(spin_lock_t *l, uint32_t s) { (void)l; (void)s; locked = 0; }
int hardware_alarm_claim_unused(bool r) { (void)r; return 1; }
void hardware_alarm_set_callback(uint n, void (*f)(uint)) { (void)n; alarm_f = f; }
bool hardware_alarm_set_target(uint n, absolute_time_t at) { (void)n; if (at <= fake_us) { alarm_at = 0; return true; } alarm_at = at; return false; }
void hardware_alarm_cancel(uint n) { (void)n; alarm_at = 0; }
void beam_core1_call(void (*f)(void)) { f(); }
static void until(uint64_t to)
{
	while (alarm_at && alarm_at <= to) {
		if (alarm_at > fake_us) fake_us = alarm_at;
		alarm_at = 0;
		alarm_f(1);
	}
	if (to > fake_us) fake_us = to;
	kick_time();
}

/* ---- the rest of the clock */
static struct store_file files[2];
static uint8_t *data[2];
static int nfiles;
int store_count(const char *kind) { (void)kind; return nfiles; }
const struct store_file *store_nth(const char *kind, int i) { (void)kind; return i >= 0 && i < nfiles ? &files[i] : NULL; }
const uint8_t *store_data(const struct store_file *f) { return data[f - files]; }
void sound_pause(void) {}
void sound_resume(void) { sid_bus_queue(time_us_32(), 0x18, 0x0F); }
void viewer_sid_reset(void) {}
void pad_picture_later(uint32_t ms) { (void)ms; }
void pad_card_begin(void) {}
void pad_card_line(char k, const char *f, ...) { (void)k; (void)f; }
void pad_card_send(void) {}
void scope_scene_snes(struct scope_dl *dl, const struct scope_snes *s) { (void)dl; CHECK(s->loaded <= 1.0f && s->length > 0, "the picture"); }

/* ---- the server: three songs of two games, from one file; each fetch takes a third of a second */
#define SONGS 3
static uint8_t server_file[SONGS][STUNE_FILE];
static uint32_t server_crc[SONGS];
static char server_list[300];
static enum fetch_state fs;
static uint64_t come_at;
static const void *come;
static uint32_t come_n, turns;
static uint8_t *come_to;
static bool dead;
const char *timesync_state(void) { return "CONNECTED"; }
uint32_t get_rand_32(void) { return (uint32_t)rand(); }
uint32_t store_crc(uint32_t c, const void *p, uint32_t n) { for (const uint8_t *b = p; n--; ) c = (c ^ *b++) * 16777619u; return c; }
void pad_picture_none(void) {}
void fetch_start(const char *url, uint8_t *to, uint32_t max)
{
	turns++;
	come = NULL;
	if (!strcmp(url, "http://mac:8766/spc.txt")) { come = server_list; come_n = (uint32_t)strlen(server_list); }
	for (int i = 0; i < SONGS; i++)
		if (!strncmp(url, "http://mac:8766/spc/", 20) && strtoul(url + 20, NULL, 16) == server_crc[i]) { come = server_file[i]; come_n = STUNE_FILE; }
	CHECK(come && come_n <= max, "%s", url);
	come_to = to;
	come_at = fake_us + 330000;
	fs = FETCH_BUSY;
}
enum fetch_state fetch_poll(void)
{
	if (fs == FETCH_BUSY && fake_us >= come_at) {
		fs = dead ? FETCH_FAILED : FETCH_DONE;
		if (!dead) memcpy(come_to, come, come_n);
	}
	return fs;
}
void fetch_stop(void) { fs = FETCH_IDLE; }
uint32_t fetch_size(void) { return come_n; }
const char *fetch_error(void) { return "no connection"; }

static void passes(float seconds, struct scope_input in)
{
	for (uint64_t end = fake_us + (uint64_t)(seconds * 1e6f); fake_us < end;) {
		const uint64_t begin = fake_us;
		until(begin + (uint64_t)(rand() % 6000));               /* (the scene's turn comes early or late) */
		update(false, in, (struct pad_state){0});
		if (state != NONE) draw(NULL);
		until(begin + 20000);
	}
}
static const struct scope_input nothing, right = {.right = true}, left = {.left = true}, fire = {.fire = true};
static void press(struct scope_input in) { passes(0.02f, in); passes(0.02f, nothing); }
static double level(uint32_t from, uint32_t n) { double x = 0; for (uint32_t i = 2 * from; i < 2 * (from + n) && i < 2 * rec_n; i++) x += rec[i] * (double)rec[i]; return sqrt(x / (2 * n)); }

/* What the song sounds like with the chip beside it */
static struct stune ref;
static struct schip ref_chip;
static int16_t *ref_out;
static uint32_t ref_n;
static void ref_told(uint32_t at, uint8_t adr, uint8_t val)
{
	if (at > ref_n) { schip_run(&ref_chip, ref_out + 2 * ref_n, (int)(at - ref_n)); ref_n = at; }
	schip_write(&ref_chip, adr, val);
}

static void song_right(int i)
{
	static uint8_t m[0x10004];
	const uint32_t n = 6 * 32000;
	int k, bad = 0, loud = 0;

	CHECK(cur == i, "song %d instead of %d", cur, i);
	for (int p = 0; state != PLAY && p < 200; p++) passes(0.02f, nothing);
	CHECK(state == PLAY, "it never plays");
	CHECK(kickp == SNES, "not the SNES' chip");
	rec_max = 7 * 32000;
	rec = calloc(rec_max, 4);
	rec_n = 0;
	const uint32_t at = (uint32_t)((next_us - t / 32 * 1000 - fake_us) * 32 / 1000);        /* the song's begin in the record */
	CHECK(t < 3 * STEP, "found late");
	passes(6.5f, nothing);
	const struct store_file *f = remote ? NULL : find(i, &k);
	if (remote) stune_load(&ref, server_file[i], STUNE_FILE, m);
	else salbum_load(&ref, store_data(f), f->size, k, m);
	ref.out = ref_told;
	ref_n = 0;
	ref_out = calloc(n + 3200, 4);
	schip_reset(&ref_chip, m);
	for (int v = 0; v < 8; v++) ref_chip.v[v].state = 3;
	stune_registers(&ref);
	for (uint32_t s = 0; s < n; s += 32) { stune_run(&ref, s + 32); ref_told(s + 32, 0x7C, 0); }
	const uint32_t all = length() < n ? length() : n;
	for (uint32_t s = 1600; s + 3200 < all; s += 3200) {
		double y = 0;
		for (uint32_t j = 2 * s; j < 2 * (s + 3200); j++) y += ref_out[j] * (double)ref_out[j];
		y = sqrt(y / 6400);
		const double x = level(at + s, 3200);
		if (x < 60 && y < 60) continue;
		loud++;
		bad += x > 1.4 * y || y > 1.4 * x;
	}
	CHECK(loud && bad * 20 <= loud, "song %d: %d of %d parts too loud or quiet", i, bad, loud);
	free(rec); free(ref_out);
	rec = ref_out = NULL;
}

static void server_test(const char *spc)
{
	FILE *f = fopen(spc, "rb");
	CHECK(f && fread(server_file[0], 1, STUNE_FILE, f) == STUNE_FILE, "%s", spc);
	fclose(f);
	int n = snprintf(server_list, sizeof server_list, "SCOPE1 %d\n", SONGS);
	for (int i = 0; i < SONGS; i++) {
		if (i) memcpy(server_file[i], server_file[0], STUNE_FILE);
		for (int k = 0; k < 8; k++) server_file[i][0x100 + 0x600 + k] += (uint8_t)(3 * i);      /* its pitches */
		server_file[i][0x2E] = (uint8_t)('1' + i);
		server_crc[i] = store_crc(0, server_file[i], STUNE_FILE);
		n += snprintf(server_list + n, sizeof server_list - (size_t)n, "%d %08x %s/%d\n", STUNE_FILE, server_crc[i], i < 2 ? "A" : "B", i + 1);
	}
	strcpy(settings.server, "mac:8766");
	cur = 0;
	enter(true);
	for (int i = 0; i < SONGS; i++) {
		song_right(i);
		CHECK(tune.title[0] == '1' + i, "the title of another");
		press(right);
		if (i) continue;                        /* once more, in the middle of the fetch and of the loading */
		passes(0.1f, nothing); press(left);
		passes(1.0f, nothing); press(right);
	}
	song_right(0);
	press(fire); song_right(2);                     /* the next game, and round */
	press(fire); song_right(0);
	settings.sound_off = true; sid_bus_mute(true);  /* the same again has to come again: it has changed its RAM */
	passes(1, nothing);
	CHECK(state == MUTED, "it plays on");
	settings.sound_off = false; sid_bus_mute(false);
	passes(0.02f, nothing);
	CHECK(state == FETCH, "from a RAM that isn't new");
	song_right(0);
	dead = true;
	press(right);
	passes(3, nothing);
	CHECK(state == FETCH && remote_state() == REMOTE_FAILED, "a dead server: %d", state);
	for (int v = 0; v < 8; v++) CHECK(!chip.v[v].gain, "a voice sounds on");
	dead = false;
	passes(2.7f, nothing);
	song_right(1);                                  /* the one that was chosen */
	leave();
	passes(2, nothing);
	CHECK(kickp == SIDS, "not the SID again");
	settings.server[0] = 0;
	remote = false;
	cur = 0;
}

int main(int argc, char **argv)
{
	const char *const spc = argc > 2 && !strcmp(argv[argc - 2], "--spc") ? argv[argc - 1] : NULL;
	if (spc) argc -= 2;
	for (int i = 1; i < argc && i < 3; i++) {
		FILE *f = fopen(argv[i], "rb");
		if (!f) return 2;
		data[nfiles] = malloc(8 << 20);
		files[nfiles].size = (uint32_t)fread(data[nfiles], 1, 8 << 20, f);
		fclose(f);
		nfiles++;
	}
	const int n = snes_tunes_count();
	freopen("/dev/null", "w", stderr);
	CHECK(n > 0, "no songs");

	sid_bus_init();
	until(fake_us + 1500000);
	CHECK(kickp == SIDS, "not the SID at the start");
	sound_resume();
	enter(true);
	for (int i = 0; i < n && i < 6; i++) {
		song_right(i);
		if (n > 1) press(right);
	}
	passes(0.3f, nothing);
	/* the other way, in the middle of the loading */
	const int was = cur;
	press(left); press(left); press(right);
	song_right((was + n - 1) % n);
	press(fire);
	int k;
	find(cur, &k);
	CHECK(k == 0, "A leads to song %d of a game", k);
	/* SOUND OFF and ON */
	passes(3, nothing);
	settings.sound_off = true; sid_bus_mute(true);
	passes(1, nothing);
	CHECK(state == MUTED, "it plays on");
	for (int v = 0; v < 8; v++) CHECK(!chip.v[v].gain, "a voice sounds on");
	settings.sound_off = false; sid_bus_mute(false);
	passes(0.02f, nothing);
	song_right(cur);
	/* the end: fades, the next one follows */
	const int last = cur;
	t = length() + fade() - 32000;
	if ((int64_t)t < 0) t = 0;
	tune.cycles = (uint64_t)t * 32;
	passes(1.3f, nothing);
	CHECK(cur == (last + 1) % n && gain == 256, "the next one doesn't follow");
	/* a stall of the main loop */
	passes(3, nothing);
	fake_us += 0; until(fake_us + 400000);
	passes(1, nothing);
	CHECK(took.slips == 1, "%u slips", took.slips);

	struct sid_bus_stats st;
	sid_bus_get_stats(&st, true);
	CHECK(!st.dropped, "%u writes dropped", st.dropped);
	printf("snes_test: %d songs, at most %u writes wait, latest %u us late", n, st.queued_max, st.late_max);

	if (spc) {
		leave();
		passes(2, nothing);
		server_test(spc);
		sid_bus_get_stats(&st, true);
		CHECK(!st.dropped, "%u writes dropped", st.dropped);
		printf("; from the server: ok");
		enter(true);
	}

	/* in and out at random, the radio's DAC mode in between */
	srand(3);
	for (int r = 0; r < 300; r++) {
		const float w = rand() % 3 ? (float)(rand() % 900) / 1000.0f : (float)(rand() % 40) / 1000.0f;
		if (state != NONE) leave();
		else if (rand() & 1) enter(true);
		else {
			sid_bus_flush();
			sid_bus_queue(time_us_32(), SID_BUS_CMD | 0x1F, 0xFC);
			passes(0.1f, nothing);
			sid_bus_flush();
			sound_resume();
		}
		passes(w, nothing);
		if (r % 10 == 9) {
			const bool on = state != NONE;
			passes(2.2f, nothing);
			CHECK(kickp == (on ? SNES : SIDS), "round %d: the SIDKick is in state %d, the scene %s", r, kickp, on ? "on" : "off");
			CHECK(on || (sid[0x18] == 0x0F && !dac), "round %d: the SID's volume is %d", r, sid[0x18]);
			for (int v = 0; !on && v < 0x18; v++) CHECK(!sid[v], "round %d: SID register %d is %d", r, v, sid[v]);
		}
	}
	printf("; 300 times in and out: ok\n");
	return 0;
}
