/* MOD TUNES from the server to the bus: mod_tunes.c, digi_play.c and remote.c as they are, a simulated clock and network.
 * `mod_test SONG.mod|SONG.xmc OUT.svg`: checks, and its picture */
#include "../src/scenes/mod_tunes.c"
#include "notes.h"
#include "crc32.h"

#include <math.h>
#include <stdlib.h>

#include "fetch.h"
#include "svg.h"
#include "sound.h"
#include "timesync.h"
#include "viewer.h"

#define CHECK(c, ...) do { if (!(c)) { printf("mod_test: line %d: ", __LINE__); printf(__VA_ARGS__); printf(" (%.3f s)\n", (double)fake_us / 1e6); exit(1); } } while (0)

struct settings settings;
uint64_t fake_us = 1000;
uint64_t time_us_64(void) { return fake_us; }
bool viewer_on(void) { return false; }
void viewer_sid(uint32_t a, uint8_t b, uint8_t c, uint32_t d) { (void)a; (void)b; (void)c; (void)d; }
void viewer_sid_reset(void) {}
static int paused;
void sound_pause(void) { paused++; }
void sound_resume(void) { paused--; }
const char *timesync_state(void) { return "CONNECTED"; }

/* files.h: here only a server */
bool files_any(void) { return settings.server[0]; }
#define SIM_NOW fake_us
#include "stick_sim.h"
bool files_or_stick(void) { return files_any() || keep_expected(); }
uint8_t *mode_ram_list(void) { return NULL; }
bool files_ready(void) { return settings.server[0] && !strcmp(timesync_state(), "CONNECTED"); }
bool files_pad_new(void) { return false; }
const char *files_name(void) { return settings.server; }
uint32_t get_rand_32(void) { return 1; }
void pad_picture_later(uint32_t ms) { (void)ms; }
void pad_picture_none(void) {}
void pad_card_begin(void) {}
void pad_card_line(char k, const char *f, ...) { (void)k; (void)f; }
void pad_card_send(void) {}

/* ---- the bus: the DAC's samples as they are due */
static bool dac_mode;
static uint32_t last_due, writes;
static uint8_t heard[44100 * 300];
void sid_bus_flush(void) { dac_mode = false; last_due = time_us_32(); }
void sid_bus_model(bool b) { (void)b; }
int sid_bus_volume(void) { return SID_BUS_LOUDEST; }
static bool lit;
void sid_bus_dac_led(bool on) { lit = on; }
void sid_bus_sid_led(bool on) { (void)on; }
enum scene app_scene(void) { return SCENE_MOD; }
void notes_option(enum note_option o) { (void)o; }
void sid_bus_get_stats(struct sid_bus_stats *s, bool r) { (void)r; memset(s, 0, sizeof *s); }
bool sid_bus_queue(uint32_t due, uint8_t reg, uint8_t val)
{
	CHECK((int32_t)(due - last_due) >= 0, "back in time");
	last_due = due;
	if (reg == (SID_BUS_CMD | 0x1F) && val == 0xFC) dac_mode = true;
	else if (reg == 0x18) {
		CHECK(dac_mode, "a sample for the SID");
		CHECK((int32_t)(due - time_us_32()) < 46000, "more than the queue holds");
		if (writes < sizeof heard) heard[writes++] = val;
	}
	return true;
}

/* ---- the server */
#define SONGS 3
static uint8_t server_file[SONGS][MOD_ROOM];
static uint32_t server_size[SONGS], server_crc[SONGS];
static char server_list[300];
static uint64_t come_at;
static const void *come;
static uint32_t come_n;
static uint8_t *come_to;
static bool dead;
void fetch_start(const char *url, uint8_t *to, uint32_t max)
{
	come = NULL;
	if (!strcmp(url, "http://stick/mod.txt")) { come = server_list; come_n = (uint32_t)strlen(server_list); }
	for (int i = 0; i < SONGS; i++) if (!strncmp(url, "http://stick/mod/", 17) && strtoul(url + 17, NULL, 16) == server_crc[i]) { come = server_file[i]; come_n = server_size[i]; }
	CHECK(come && come_n <= max && to >= room && to + come_n <= room + sizeof room, "%s", url);
	sim_at = keep_ready();
	CHECK(sim_at || files_ready(), "nobody to ask");
	CHECK(!sim_at || (!on && !dac_mode), "the DAC still plays");
	CHECK(!sim_at || to + come_n <= sim_mem, "the stick's memory in the file's place");
	CHECK(!sim_at || sim_mem + sim_n <= (uint8_t *)(&mem + 1), "the stick's memory outside");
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

static struct scope_dl dl;
static int most_orbits;
static void passes(float seconds, struct scope_input in)
{
	for (const uint64_t end = fake_us + (uint64_t)(seconds * 1e6f); fake_us < end; fake_us += 20000) {
		update(false, in, (struct pad_state){0});
		sim_pass(remote_wants_stick());
		digi_update();
		if (state == NONE) continue;
		scope_dl_begin(&dl, 0, 0);
		draw(&dl);
		CHECK(!dl.dropped, "too much for the list");
		if (scope_dl_orbits(&dl) > most_orbits) most_orbits = scope_dl_orbits(&dl);
	}
}
static const struct scope_input nothing, right = {.right = true}, left = {.left = true}, fire = {.fire = true};
static void press(struct scope_input in) { passes(0.02f, in); passes(0.02f, nothing); }
static void until_plays(int i)
{
	for (int p = 0; state != PLAY && p < 400; p++) passes(0.02f, nothing);
	CHECK(state == PLAY && cur == i, "song %d in state %d instead of %d", cur, state, i);
}
/* The last second of what was heard: how loud */
static double level(void)
{
	double x = 0;
	for (uint32_t i = writes - 40000; i < writes; i++) x += (heard[i] - 127.5) * (heard[i] - 127.5);
	return sqrt(x / 40000);
}

int main(int argc, char **argv)
{
	FILE *f = argc == 3 ? fopen(argv[1], "rb") : NULL;
	if (!f) return 2;
	const uint32_t size = (uint32_t)fread(server_file[0], 1, MOD_ROOM, f);
	fclose(f);
	int n = snprintf(server_list, sizeof server_list, "SCOPE1 %d\n", SONGS);
	for (int i = 0; i < SONGS; i++) {
		memcpy(server_file[i], server_file[0], size);
		server_file[i][xmc_is(server_file[0], size) ? 30 : 0] = (uint8_t)('1' + i);
		server_size[i] = i == 1 ? MOD_ROOM : size;      /* one that fills the memory: none beside it */
		server_crc[i] = crc32(server_file[i], server_size[i]);
		n += snprintf(server_list + n, sizeof server_list - (size_t)n, "%u %08x %d\n", server_size[i], server_crc[i], i + 1);
	}
	strcpy(settings.server, "mac:8766");
	enter(true);
	until_plays(0);
	passes(4, nothing);

	/* what is heard is what the player makes */
	static struct song ref;
	static float a[44100 * 3];
	song_load(&ref, server_file[0], size, 44100);
	song_run(&ref, a, 44100 * 3);
	float g = LOUD;
	int off = 0;
	for (int i = 0; i < 44100 * 3; i++) {
		if (fabsf(a[i]) * g > 1.0f) g = 1.0f / fabsf(a[i]);
		off += fabsf((float)heard[i + 2] - (a[i] * g + 1.0f) * 127.5f) > 1.5f;  /* (the middle at the start, and the resampler's first) */
	}
	CHECK(!off, "%d samples of 3 s are others", off);
	struct digi_stats ds;
	digi_get_stats(&ds);
	CHECK(!ds.gaps, "%u gaps", ds.gaps);
	CHECK(level() > 10, "too quiet: %f", level());

	passes(8, nothing);
	CHECK(svg_list(argv[2], &dl, 800), "%s", argv[2]);
	press(right); until_plays(1); CHECK(song_title(&mem.song)[0] == '2', "the title of another");
	passes(2, nothing);
	press(left); until_plays(0);
	press(left); until_plays(2);
	press(right); until_plays(0);
	press(fire); CHECK(song_played(&mem.song) < 44100 / 5, "not from its start");
	/* in the middle of a fetch */
	press(right); press(right); press(left); until_plays(1);
	/* the end: the next one */
	passes((float)length / 44100.0f + 1.0f, nothing);
	CHECK(cur == 1 && song_played(&mem.song) > length, "it doesn't fade");
	passes(FADE + 1, nothing);
	until_plays(2);
	/* the LED: MOD TUNES' own value, at once and at each start; the radio's is none of ours */
	CHECK(lit, "the LED isn't on");
	dac_led(DAC_RADIO, false);
	CHECK(lit && dac_led_on(DAC_MOD), "dark by the radio's value");
	dac_led(DAC_MOD, false);
	CHECK(!lit, "not dark at once");
	/* sound off and on: it goes on where it was */
	settings.sound_off = true;
	passes(0.1f, nothing);
	const uint32_t at = song_played(&mem.song);
	passes(2, nothing);
	CHECK(!on && !dac_mode && song_played(&mem.song) == at, "it plays on without sound");
	settings.sound_off = false;
	passes(0.5f, nothing);
	CHECK(on && song_played(&mem.song) > at, "it doesn't go on");
	/* ---- from the USB stick, no server: as many songs at once as fit, the largest alone beside a small memory for the stick */
	leave();
	settings.server[0] = 0;
	sim_stick = true;
	cur = 0;
	enter(true);
	until_plays(0);
	passes(1, nothing);
	const int first = sim_sessions;
	CHECK(first == 1 && !sim_session, "%d sessions", first);
	press(right); until_plays(1);
	CHECK(sim_small && sim_sessions == first + 1 && !memcmp(room, server_file[1], MOD_ROOM), "the largest isn't whole");
	passes(2, nothing);
	CHECK(level() > 10, "silent");
	press(right); until_plays(2);
	CHECK(!memcmp(room, server_file[2], size), "not whole");
	passes(1, nothing);
	const int had_ = sim_sessions;
	press(right); CHECK(state == PLAY && cur == 0 && sim_sessions == had_, "the next one should be here");
	passes(1, nothing);
	press(left); CHECK(state == PLAY && cur == 2 && sim_sessions == had_, "and the one before");
	press(left); press(left); press(right); until_plays(1);
	/* pulled out: nothing; back again, with the scene */
	sim_pulled = true;
	press(right);
	passes(10, nothing);
	CHECK(state == FETCH && !sim_session, "from where?");
	leave();
	sim_pulled = false;
	enter(true);
	until_plays(2);
	leave();
	/* pulled out, and a server */
	strcpy(settings.server, "mac:8766");
	sim_pulled = true;
	enter(true);
	until_plays(2);
	passes(1, nothing);
	CHECK(!sim_session, "the stick again");
	dead = true;
	press(right); press(right);
	passes(2, nothing);
	CHECK(state == FETCH && remote_state() == REMOTE_FAILED, "a dead server");
	passes(1.1f, nothing);
	CHECK(level() < 2, "it isn't silent");
	dead = false;
	passes(6, nothing);
	until_plays(cur);
	/* in and out at random */
	srand(2);
	for (int r = 0; r < 400; r++) {
		if (state != NONE && rand() % 3 == 0) { leave(); CHECK(!digi_playing() && !dac_mode && !paused, "it has the SID still"); }
		else if (state == NONE) enter(true);
		else press(rand() & 1 ? right : rand() & 1 ? left : fire);
		passes((float)(rand() % 900) / 1000.0f, nothing);
	}
	if (state == NONE) enter(true);
	until_plays(cur);
	leave();
	CHECK(!paused, "the clock's sounds don't come back");
	printf("mod_test: %d songs from the server, sound as the player makes it; the picture has at most %d orbits; 400 times in, out and on: ok\n", SONGS, most_orbits);
	return 0;
}
