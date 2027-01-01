/* SNES TUNES from the scene to the sound: snes_tunes.c and sid_bus.c as they are, simulated hardware (fake/), and a
 * SIDKick as far as we know it: its own firmware's restarts, the loader, our SNES firmware (common/snes).
 * `snes_test SONG.spc [OUT]`: OUT.usb what the viewer's page gets over USB from the middle of the song on (viewer.c as it
 * is), OUT.raw what the SIDKick plays meanwhile, for simulator/tools/snes-check.js */
#define SID_KICK
#define SID_BUS_PARALLEL        /* its pins are the easiest to read; the rest is the same */
/* (-DSID_BUS_WIRE: with the SIDKick's wire back) */
#include "../src/sound/sid_bus.c"
#define stats scene_stats
#include "../src/scenes/snes_tunes.c"
#include "crc32.h"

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
static uint64_t config_us;               /* its config mode, until 25 ms without a write to it */
static uint8_t config_at, led_byte = 1; /* its LED: config byte 51 */
static uint8_t loud_byte = 14, loud_now = 14;   /* its volume: config byte 3; applied */
static uint64_t applies_us;              /* $FE: until then it applies its settings and hears nothing */
static int config_wrong;                /* other bytes written that aren't what it has (../sidkick/test/led.py: its own code) */
static uint32_t word, junk;
static uint64_t asked_us;               /* $FF, $FB came */
static int deaf;                        /* so many restarts its loader misses the word */
static struct schip chip;
static struct slink_rx rx;
static uint64_t heard_from;             /* samples made */
static int16_t *rec;
static uint32_t rec_n, rec_max;

/* its wire back, and the clock's UART */
static uint8_t fifo[32];
static uint32_t fifo_n;
static uint64_t told_us;
#ifdef SID_BUS_WIRE
#define WIRED 1
#else
#define WIRED 0                         /* without the wire back nobody knows, and who sends scales */
#endif
static bool knows = true;               /* the volume (SLINK_LOUD): an older firmware of ours doesn't */
static uint32_t lose, lost_n;           /* one of so many writes, */
bool uart_is_readable(int u) { (void)u; return fifo_n; }
struct fake_uart *uart_get_hw(int u)
{
	static struct fake_uart f;
	(void)u;
	f.dr = fifo[0];
	memmove(fifo, fifo + 1, --fifo_n);
	return &f;
}
static void kick_tells(void)
{
	uint8_t b[SBACK_SIZE];
	if (fake_us - told_us < SBACK_EVERY_US) return;
	told_us = fake_us;
	sback_pack(b, &(struct sback){ .on = true, .busy = 50, .up_ms = (uint32_t)((fake_us - since) / 1000), .gaps = (uint16_t)rx.gaps, .volume = knows ? rx.volume + 1 : 0 });
	for (int i = 0; i < SBACK_SIZE; i++) if (fifo_n < sizeof fifo) fifo[fifo_n++] = b[i];
}

static void kick_time(void)
{
	if (kickp == LOADER && fake_us > since + 60000) { kickp = STARTS_SID; since = fake_us; }
	if (kickp == STARTS_SID && fake_us - since > 380000) { kickp = SIDS; memset(sid, 0, sizeof sid); dac = false; config_us = 0; }   /* (its settings stay: $F9 doesn't load them) */
	if (kickp == STARTS_SNES && fake_us - since > 60000) {
		kickp = SNES;
		schip_reset(&chip, chip_ram);
		slink_listen(&rx, &chip);
		heard_from = fake_us * 32 / 1000;
	}
	if (kickp != SNES) return;
	kick_tells();
	for (uint64_t to = fake_us * 32 / 1000; heard_from < to; heard_from++) {
		int16_t s[2];
		schip_run(&chip, s, 1);
		if (rec && rec_n < rec_max) { rec[2 * rec_n] = s[0]; rec[2 * rec_n++ + 1] = s[1]; }
	}
}
static bool deaf_now;
static void reboot(void) { led_byte = 1; loud_byte = loud_now = 14; kickp = LOADER; since = fake_us + 3000; word = 0; deaf_now = deaf > 0; if (deaf) deaf--; }
static void kick_hears(uint8_t adr, uint8_t val)
{
	kick_time();
	switch (kickp) {
	case LOADER:
		/* right behind $FF, $FB: its firmware sets itself up anew instead, without the loader (seen on the chip, 4 times of 6) */
		if (adr == 0x1F && val == 0xF9 && asked_us && fake_us - asked_us < 1000) { kickp = STARTS_SID; since = fake_us; break; }
		if (!deaf_now && fake_us >= since && slink_word(&word, adr, val)) { kickp = STARTS_SNES; since = fake_us; } break;
	case SNES:
		if (lose && rand() % lose == 0) { lost_n++; break; }
		if (!knows && adr == 0x1F && (val & 0xF0) == SLINK_LOUD) { rx.gaps++; break; }
		if (slink_heard(&rx, adr, val) == SLINK_TO_SID) reboot(); break;
	case SIDS:
		if (fake_us < applies_us) break;
		if (config_us && fake_us - config_us < 25000 && !(adr == 0x1F && (val == 0xFB || val == 0xFF))) {   /* every write is the config's */
			config_us = 0;
			if (adr == 0x1D && val == 0xFE) { applies_us = fake_us + 8000; loud_now = loud_byte; }
			if (adr == 0x1E) { config_at = val >= 224 ? val - 224 : 0; config_us = fake_us; }   /* 64 bytes at a time, else */
			else if (adr == 0x1D && val < 0xFA) { if (config_at == 51) led_byte = val;
				else if (config_at == 3) loud_byte = val;
				else if (config_at == 1 || config_at == 2) config_wrong += val != (config_at == 1 ? 12 : 1);
				else if (config_at) config_wrong += val != (config_at == 40 || config_at == 48 ? 1 : config_at == 42 ? 0x34 : config_at == 45 ? 0x37 : config_at == 46 ? 0xAA : config_at == 49 ? 0x0A : config_at == 50 ? 0xA0 : 0);
				config_at++; config_us = fake_us; }
		}
		else if (adr == 0x1F && val == 0xFF) config_us = fake_us;
		else if (adr == 0x1F && val == 0xFB && config_us && fake_us - config_us < 25000) { reboot(); asked_us = fake_us; }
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
void sound_pause(void) {}
void sound_resume(void) { sid_bus_queue(time_us_32(), 0x18, 0x0F); }

/* ---- USB, for viewer.c: its buffer, 800 bytes a millisecond; written down with the time */
static FILE *usb;
static uint32_t usb_full;
static uint64_t usb_at;
uint32_t tud_cdc_write_available(void)
{
	const uint64_t gone = (fake_us - usb_at) * 8 / 10;
	usb_at = fake_us;
	usb_full = gone < usb_full ? usb_full - (uint32_t)gone : 0;
	return 16384 - usb_full;
}
void stdio_flush(void) {}
int stdio_put_string(const char *s, int len, bool newline, bool cr)
{
	(void)newline; (void)cr;
	const uint32_t head[2] = { (uint32_t)fake_us, (uint32_t)len };
	CHECK((uint32_t)len <= tud_cdc_write_available(), "a packet cut");
	usb_full += (uint32_t)len;
	if (usb) { fwrite(head, 4, 2, usb); fwrite(s, 1, (size_t)len, usb); }
	return len;
}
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

/* files.h: here only a server */
bool files_any(void) { return settings.server[0]; }
/* no stick here */
enum files_from files_from(void) { return FROM_SERVER; }
bool files_or_stick(void) { return files_any(); }
bool keep_expected(void) { return false; }
bool keep_ready(void) { return false; }
void keep_again(void) {}
void keep_leave(void) {}
bool stick_memory(uint8_t *at, uint32_t n) { (void)at; (void)n; return true; }
uint8_t *mode_ram_list(void) { return NULL; }
bool files_ready(void) { return settings.server[0] && !strcmp(timesync_state(), "CONNECTED"); }
bool files_pad_new(void) { return false; }
const char *files_name(void) { return settings.server; }
static int noted;
void notes_option(enum note_option o) { noted += o == NOTE_SNES; }
uint32_t get_rand_32(void) { return (uint32_t)rand(); }
void pad_picture_none(void) {}
void fetch_start(const char *url, uint8_t *to, uint32_t max)
{
	turns++;
	come = NULL;
	if (!strcmp(url, "http://stick/spc.txt")) { come = server_list; come_n = (uint32_t)strlen(server_list); }
	for (int i = 0; i < SONGS; i++)
		if (!strncmp(url, "http://stick/spc/", 17) && strtoul(url + 17, NULL, 16) == server_crc[i]) { come = server_file[i]; come_n = STUNE_FILE; }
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
		static struct scope_dl empty;
		viewer_frame(&empty, VIEWER_TUNES);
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
	int bad = 0, loud = 0;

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
	stune_load(&ref, server_file[i], STUNE_FILE, m);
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

static uint32_t up_took, heal_ms;
/* Writes lost for a while: how long until the SIDKick's RAM is the song's again, where that rests */
static uint32_t apart(void)
{
	uint32_t n = 0;
	for (uint32_t k = 0x200; k < 0xFFC0; k++) n += chip_ram[k] != ram[k];
	return n;
}
static void loss_test(void)
{
	while (state != PLAY) passes(0.02f, nothing);
	passes(4, nothing);
	const uint32_t before = apart();
	lost_n = 0;
	lose = 20;
	for (uint32_t k = 0x9000; k < 0x9800; k++) ram[k] ^= 0x55;      /* (else little is on its way) */
	for (int k = 0x9000 >> 5; k < 0x9800 >> 5; k++) spc_dirty[k >> 5] |= 1u << (k & 31);
	passes(0.5f, nothing);
	lose = 0;
	const uint64_t from = fake_us;
	CHECK(lost_n > 20 && apart() > before + 100, "nothing lost: %u, %u", lost_n, apart());
	while (apart() > before) { passes(0.02f, nothing); CHECK(fake_us - from < 15000000, "never whole again: %u, before %u", apart(), before); }
	heal_ms = (uint32_t)(fake_us - from) / 1000;
#ifdef SID_BUS_WIRE
	CHECK(heal_ms < 4000, "the loss was told, and still %u ms", heal_ms);
#endif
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
		server_crc[i] = crc32(server_file[i], STUNE_FILE);
		n += snprintf(server_list + n, sizeof server_list - (size_t)n, "%d %08x %s/%d\n", STUNE_FILE, server_crc[i], i < 2 ? "A" : "B", i + 1);
	}
	strcpy(settings.server, "mac:8766");
	in_order = true;
	cur = 0;
	enter(true);
	const uint64_t asked = fake_us;
	while (!sid_bus_up()) until(fake_us + 1000);
	up_took = (uint32_t)(fake_us - asked) / 1000;
	for (int i = 0; i < SONGS; i++) {
		song_right(i);
		CHECK(tune.title[0] == '1' + i, "the title of another");
		press(right);
		if (i) continue;                        /* once more, in the middle of the fetch and of the loading */
		passes(0.1f, nothing); press(left);
		passes(1.0f, nothing); press(right);
	}
	song_right(0);
	loss_test();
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
	/* the end: fades, the next one follows */
	t = length() + fade() - 32000;
	if ((int64_t)t < 0) t = 0;
	tune.cycles = (uint64_t)t * 32;
	passes(1.8f, nothing);
	CHECK(cur == 2 && gain == 256, "the next one doesn't follow");
	for (int p = 0; state != PLAY && p < 200; p++) passes(0.02f, nothing);
	/* a stall of the main loop */
	until(fake_us + 400000);
	passes(1, nothing);
	CHECK(took.slips == 1, "%u slips", took.slips);
	leave();
	passes(2, nothing);
	CHECK(kickp == SIDS, "not the SID again");
	passes(1, nothing);
}

/* The random order: each song once, back, another game, one asked for, and the menu's switch at any moment */
static int comes(void)
{
	for (int p = 0; (state == FETCH || state == NONE) && p < 300; p++) passes(0.02f, nothing);
	CHECK(state != FETCH, "no song comes");
	CHECK(tune.title[0] == '1' + cur && remote_number() == cur, "%c plays as song %d", tune.title[0], cur + 1);
	return cur;
}
static void random_test(void)
{
	int first[SONGS] = {0}, asked = 0;

	in_order = false;
	for (int i = 0; i < 40; i++) {
		if (i % 4 == 3) snes_tunes_choose(asked = i % SONGS);
		enter(true);
		const int a = comes();
		CHECK(i % 4 != 3 || a == asked, "song %d, not the %d. asked for", a, asked);
		first[a] += i % 4 != 3;
		press(right);
		const int b = comes();
		press(right);
		const int c = comes();
		CHECK(a != b && b != c && a != c, "a song twice: %d %d %d", a, b, c);
		press(left);
		CHECK(comes() == b, "left isn't the one before");
		press(fire);                            /* 0 and 1 are one game, 2 the other */
		CHECK((comes() == 2) != (b == 2), "A: song %d after %d", cur, b);
		const int now = cur;
		noted = 0;
		own_menu.change(0, 1);                  /* as in its menu */
		CHECK(noted == 1 && !strcmp(own_menu.value(0), "IN ORDER"), "the menu: %s", own_menu.value(0));
		passes(0.1f, nothing);
		CHECK(state != FETCH && cur == now, "another song by the switch");
		press(right);
		if (i & 1) comes();
		CHECK(cur == (now + 1) % SONGS, "in order: %d after %d", cur, now);
		in_order = false;                /* also while it is on its way */
		passes(0.02f, nothing);
		CHECK(comes() == (now + 1) % SONGS, "another by the switch back");
		leave();
		passes(1, nothing);
	}
	for (int i = 0; i < SONGS; i++) CHECK(first[i], "never begins with song %d", i);
	in_order = true;
}

static void viewer_test(const char *to)
{
	char name[300];
	uint32_t skipped, lost;

	passes(2, nothing);
	enter(true);
	press(fire);
	for (int p = 0; state != PLAY && p < 300; p++) passes(0.02f, nothing);
	passes(3, nothing);
	CHECK(state == PLAY, "it never plays");
	snprintf(name, sizeof name, "%s.usb", to);
	usb = fopen(name, "wb");
	rec_max = 12 * 32000;
	rec = calloc(rec_max, 4);
	rec_n = 0;
	const uint32_t from = (uint32_t)fake_us;
	CHECK(viewer_key(0x02), "not its key");
	passes(12.2f, nothing);
	viewer_stats(&skipped, &lost);
	CHECK(!skipped && !lost, "the page: %u frames skipped, %u writes lost", skipped, lost);
	viewer_key(0x03);
	fclose(usb);
	snprintf(name, sizeof name, "%s.raw", to);
	usb = fopen(name, "wb");
	fwrite(&from, 4, 1, usb);
	fwrite(rec, 4, rec_n, usb);
	fclose(usb);
	usb = NULL;
	free(rec);
	rec = NULL;
	leave();
}

int main(int argc, char **argv)
{
	if (argc != 2 && argc != 3) return 2;
	freopen("/dev/null", "w", stderr);
	sid_bus_init();
	until(fake_us + 1500000);
	CHECK(kickp == SIDS, "not the SID at the start");
	sound_resume();
	server_test(argv[1]);
	struct sid_bus_stats st;
	sid_bus_get_stats(&st, true);
	CHECK(!st.dropped, "%u writes dropped", st.dropped);
#ifdef SID_BUS_WIRE
	CHECK(up_took < 300, "it said it was up, and still %u ms", up_took);
#endif
	printf("snes_test%s: %d songs from the server, at most %u writes wait, latest %u us late; the SNES in %u ms, writes lost made good in %u ms",
#ifdef SID_BUS_WIRE
		" with the wire back",
#else
		"",
#endif
		SONGS, st.queued_max, st.late_max, up_took, heal_ms);
	random_test();
#ifdef SID_BUS_WIRE
	for (deaf = 2, enter(true); deaf || !sid_bus_up();) {   /* its loader misses the word twice: started anew until it says so */
		passes(0.1f, nothing);
		CHECK(fake_us < 1000000000000ull, "never up");
	}
	CHECK(kickp == SNES, "not the SNES' chip at the third try");
	leave();
	passes(1.5f, nothing);
#endif
	enter(true);

	/* the LED in the DAC mode: dark from the menu, at once and at each start of it; on again as the SID and for the SNES */
	leave();
	passes(1.5f, nothing);
	led_byte = 0;                           /* dark from before the clock's restart */
	sid_bus_restart();
	passes(1.0f, nothing);
	CHECK(kickp == SIDS && led_byte == 1, "the LED isn't on: state %d, %d", kickp, led_byte);
	for (int r = 0; r < 4; r++) {
		sid_bus_flush();                /* (r odd: into the DAC mode while it still starts) */
		if (!(r & 1)) passes(0.7f, nothing);
		if (r == 2) { sid_bus_dac_led(false); CHECK(!dac && led_byte == 1, "dark as the SID"); }
		sid_bus_queue(time_us_32(), SID_BUS_CMD | 0x1F, 0xFC);
		sid_bus_queue(time_us_32(), 0x18, 77);
		passes(0.7f, nothing);
		CHECK(dac && led_byte == (r < 2) && !config_us && sid[0x18] == 77, "round %d: DAC mode %d, LED %d, sample %d", r, dac, led_byte, sid[0x18]);
		sid_bus_dac_led(r >= 2);        /* changed while it plays, there and back */
		CHECK(dac && led_byte == (r >= 2) && !config_us, "round %d: not changed at once", r);
		sid_bus_queue(time_us_32(), 0x18, 99);
		passes(0.01f, nothing);
		CHECK(sid[0x18] == 99, "round %d: the sample after it is lost", r);
		sid_bus_dac_led(r < 2);
		CHECK(led_byte == (r < 2), "round %d: not back", r);
	}
	/* from one scene to the other, each with its own value: between them the clock's sounds tell it its chip */
	for (int r = 0; r < 4; r++) {
		sid_bus_flush();
		sid_bus_model(false);
		passes(1.0f, nothing);
		CHECK(kickp == SIDS && !dac && led_byte == 1, "between two scenes, round %d: LED %d", r, led_byte);
		sid_bus_flush();
		sid_bus_dac_led(r & 1);
		sid_bus_queue(time_us_32(), SID_BUS_CMD | 0x1F, 0xFC);
		passes(0.1f, nothing);
		CHECK(dac && led_byte == (r & 1), "the other scene, round %d: LED %d", r, led_byte);
	}
	sid_bus_dac_led(false);
	sid_bus_flush();
	passes(0.7f, nothing);
	CHECK(!config_wrong, "%d other settings changed", config_wrong);
	CHECK(kickp == SIDS && !dac && led_byte == 1, "as the SID again: LED %d", led_byte);
	/* dark as the SID, too (GAME BOY): at once, over a new chip, a restart and the DAC mode; its notes go on */
	sid_bus_sid_led(false);
	CHECK(led_byte == 0 && !config_us, "not dark at once as the SID");
	sid_bus_queue(time_us_32(), 0x18, 5);
	passes(0.01f, nothing);
	CHECK(sid[0x18] == 5, "the note after it is lost: %d", sid[0x18]);
	sid_bus_restart();
	passes(1.0f, nothing);
	CHECK(kickp == SIDS && led_byte == 0, "lit after a restart");
	sid_bus_dac_led(true);
	sid_bus_queue(time_us_32(), SID_BUS_CMD | 0x1F, 0xFC);
	passes(0.1f, nothing);
	CHECK(dac && led_byte == 1, "dark in the DAC mode by the SID's value");
	sid_bus_flush();
	passes(1.0f, nothing);
	CHECK(!dac && led_byte == 0, "lit after the DAC mode");
	sid_bus_model(!sid_bus_8580());         /* it hears nothing while it applies that: */
	sid_bus_sid_led(true);
	CHECK(led_byte == 0, "sent to one that doesn't hear");
	passes(0.02f, nothing);
	sid_bus_queue(time_us_32(), 0x18, 6);
	passes(0.05f, nothing);
	CHECK(led_byte == 1 && sid[0x18] == 6 && !config_wrong, "not on again with the next note: LED %d, volume %d", led_byte, sid[0x18]);
	sid_bus_model(!sid_bus_8580());
	passes(0.05f, nothing);
	sid_bus_dac_led(false);
	/* the volume: turned fast (one while it applies the last: with the next write), and still there after a restart */
	CHECK(loud_now == 14, "a volume of %d from the start", loud_now);
	for (int v = 13; v >= 5; v--) sid_bus_set_volume(v);
	sid_bus_queue(time_us_32() + 1000, 0x18, 9);
	passes(0.1f, nothing);
	CHECK(loud_now == 5 && sid[0x18] == 9 && !config_wrong, "turned to 5: %d, $D418 %d, %d others", loud_now, sid[0x18], config_wrong);
	sid_bus_restart();
	passes(1.0f, nothing);
	CHECK(kickp == SIDS && loud_now == 5, "after a restart: %d", loud_now);
	sid_bus_queue(time_us_32(), SID_BUS_CMD | 0x1F, 0xFC);
	passes(0.02f, nothing);
	sid_bus_set_volume(7);                  /* in the DAC mode it waits */
	passes(0.02f, nothing);
	CHECK(dac && loud_now == 5 && !config_us, "sent in the DAC mode");
	sid_bus_flush();
	passes(1.0f, nothing);
	CHECK(!dac && loud_now == 7, "after the DAC mode: %d", loud_now);
	enter(true);

	/* in and out at random, the radio's DAC mode in between */
	srand(3);
	for (int r = 0; r < 300; r++) {
		const float w = rand() % 3 ? (float)(rand() % 900) / 1000.0f : (float)(rand() % 40) / 1000.0f;
		const int turned = rand() % 15;
		if (r % 3 == 0) sid_bus_set_volume(turned);
		if (state != NONE) leave();
		else if (rand() & 1) { if (kickp != SNES) knows = r % 5; enter(true); }
		else {
			sid_bus_flush();
			sid_bus_queue(time_us_32(), SID_BUS_CMD | 0x1F, 0xFC);
			passes(0.1f, nothing);
			CHECK(!dac || kickp != SIDS || !led_byte, "round %d: the LED is on", r);
			sid_bus_flush();
			sound_resume();
		}
		passes(w, nothing);
		if (r % 10 == 9) {
			const bool on = state != NONE;
			passes(2.2f, nothing);
			CHECK(kickp == (on ? SNES : SIDS), "round %d: the SIDKick is in state %d, the scene %s", r, kickp, on ? "on" : "off");
			CHECK(on || led_byte == 1, "round %d: the LED stayed dark", r);
			CHECK(on || loud_now == sid_bus_volume(), "round %d: the volume is %d, not %d", r, loud_now, sid_bus_volume());
			CHECK(!on || (knows && WIRED ? rx.volume == sid_bus_volume() && sid_bus_gain() == 14 : sid_bus_gain() == sid_bus_volume()), "round %d: as the SNES a volume of %d, not %d, gain %d, it %s", r, rx.volume, sid_bus_volume(), sid_bus_gain(), knows ? "knows" : "doesn't");
			for (int k = 0; on && state == PLAY && k < 4; k++) CHECK(tx.reg[k << 4 | 0x0C] == faded(k), "round %d: the SNES' volume %d", r, k);
			CHECK(on || (sid[0x18] == 0x0F && !dac), "round %d: the SID's volume is %d", r, sid[0x18]);
			for (int v = 0; !on && v < 0x18; v++) CHECK(!sid[v], "round %d: SID register %d is %d", r, v, sid[v]);
		}
	}
	printf("; 300 times in and out: ok\n");
	if (argc == 3) {
		if (state != NONE) leave();
		viewer_test(argv[2]);
	}
	return 0;
}
