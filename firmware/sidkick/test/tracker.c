/* A tracker's song out of the SIDKick's RAM, and samples by the bus (src/tracker.c, src/player.c), with what the clock asks and hears
 * (../common/snes/sfile.c, ../common/mod/told.c):  tracker SONG... */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dac.h"
#include "player.h"
#include "sfile.h"
#include "song.h"
#include "tracker.h"

#define MUST(c) do { if (!(c)) { printf("tracker: line %d: %s\n", __LINE__, #c); return 1; } } while (0)

static struct player player;
static uint8_t ram[0x10000];

/* ---- the bus, and the DAC with a clock of its own */
#define BUS 8192
static struct bus_write bus[BUS];
static uint32_t head, tail;
static uint32_t now = 1000;
static double played = 100, hz = 32000, off = 1.0;     /* off: how much faster the SIDKick's crystal is */
static int trim;
static struct sfile_ask asked;
static bool is_asked;
static void write(uint32_t us, uint8_t adr, uint8_t val) { bus[head++ % BUS] = (struct bus_write){ us, adr, val }; }
static bool take(struct bus_write *w)
{
	static struct sfile_heard h;
	struct sfile_ask a;
	if (head == tail || (int32_t)(bus[tail % BUS].us - now) > 0) return false;
	*w = bus[tail++ % BUS];
	if (sfile_heard(&h, w->adr, w->val, &a)) {
		asked = a;
		is_asked = true;
		if (a.dac) { if (a.from & 0xFFFF) tracker_stop(); player.dac = a.from & 0xFFFF; }
	}
	return true;
}
static void request(const struct sfile_ask *a)
{
	uint8_t b[SFILE_REQUEST];
	const uint32_t n = sfile_request(b, a);
	for (uint32_t i = 0; i < n; i++) write(now, i ? SFILE_MORE : SFILE_BEGIN, b[i]);
}
static void rate(uint32_t to, int faster) { hz = to; trim = faster; }

static int16_t *heard;          /* what the DAC plays, from its sample `from` on */
static uint32_t from, most, made;
static uint32_t backwards;
static void put(uint32_t at, int16_t l, int16_t r)
{
	if (l != r) backwards++;
	if ((int32_t)(at - (uint32_t)played) < 0 || at - (uint32_t)played >= DAC_RING) backwards++;
	if (at - from < most) heard[at - from] = l;
	made = at;
}
static uint32_t events;
static void run(uint32_t us)
{
	for (const uint32_t to = now + us; (int32_t)(to - now) > 0;) {
		enum slink_event e;
		const uint32_t d = 20 + (uint32_t)rand() % 200;
		now += d;
		played += d * hz * off * (1 + trim * 73e-6) / 1e6;
		player_run(&player, now, (uint32_t)played, &e);
		if (e != SLINK_NONE) events = e;
	}
}
static void record(uint32_t n) { free(heard); heard = calloc(n, 2); most = n; from = (uint32_t)played; }

/* ---- a song */
static struct told told;
static uint32_t tellings;
static void song(const uint8_t *d, uint32_t n) { if (told_read(&told, d, n)) tellings++; }

static uint8_t *file;
static size_t size;
static int plays(const char *name)
{
	static uint8_t ring[4096], out[SFILE_MOST + 4 + SFILE_ROUND];
	static struct sfile_rx rx = { .ring = ring, .mask = sizeof ring - 1, .song = song };
	static struct song ref, shown;
	uint32_t wr = rx.rd;
	FILE *f = fopen(name, "rb");

	MUST(f);
	file = realloc(file, TRACKER_ROOM);
	size = fread(file, 1, TRACKER_ROOM, f);
	fclose(f);
	/* asked for, over the bus */
	rx.ask = (struct sfile_ask){ .number = (uint8_t)rand(), .speed = 10, .song = true, .from = sfile_sounds(7, SLINK_LOUDEST, 0) };
	strcpy(rx.ask.name, "scope-clock/mod/00000001");
	is_asked = false;
	request(&rx.ask);
	run(5000);
	MUST(is_asked && asked.song && !asked.write && !asked.dac && asked.from == rx.ask.from && !strcmp(asked.name, rx.ask.name));
	tracker_stop();
	for (int i = 0; i < 50 && !tracker_silent(); i++) run(1000);
	MUST(tracker_silent());
	run(20000);
	memcpy(tracker_room(), file, size);
	tracker_pause(false);
	record(32000 * 20);
	MUST(tracker_begin(size));
	MUST(song_load(&ref, file, size, TRACKER_RATE));
	const uint32_t length = song_length(&ref);
	shown = ref;
	tellings = 0;
	for (int i = 0; i < 1000; i++) {
		run(20000);
		uint32_t n = tracker_tells(out + 5);
		for (int k = 0; !n && k < 10; k++) { run(500); n = tracker_tells(out + 5); }
		MUST(n);
		const uint32_t len = sfile_pack(out, SFILE_SONG, rx.ask.number, n);
		for (uint32_t k = 0; k < len; k++) {
			const bool bad = i % 10 == 5 && k == len / 2;    /* each tenth is broken */
			ring[wr++ & rx.mask] = out[k] ^ bad;
		}
		const uint32_t were = tellings;
		MUST(!sfile_take(&rx, wr, NULL));
		MUST(tellings == were + (i % 10 != 5));
		if (i % 10 == 5) continue;
		MUST(told.state == TOLD_PLAYS && told.s.channels == song_channels(&ref) && !strncmp(told.title, song_title(&ref), 20));
		MUST(told.s.length == (int)(length / TRACKER_RATE) + TOLD_FADE);
		MUST(abs(told.s.seconds - (i + 1) / 50) <= 3 + i / 300);
	}
	MUST(tellings > 700 && rx.bad);
	/* the same as the player's own, at half or less: from the first sample on, but for the 8 ms in which it gets loud */
	uint32_t at = 0;
	while (at < most && !heard[at]) at++;
	MUST(at < 32000 * 2);
	float *const r = malloc(sizeof(float) * most);
	for (uint32_t i = 0; i < most; i += 32) song_run(&ref, r + i, 32);
	uint32_t first = 0;
	while (first < most && fabsf(r[first] * 0.5f * (first < 256 ? (float)(first + 1) / 256 : 1.0f) * 32767.0f) < 0.5f) first++;
	float peak = 0, worst = 0;
	float loud = 0.5f;
	for (uint32_t i = 0; i + at < most && i + first < most && i + first + 32 < length; i++) {
		const float x = fabsf(r[first + i]);
		if (x * loud > 1.0f) loud = 1.0f / x;   /* what is too loud turns it down */
		const float w = r[first + i] * loud * 32767.0f;
		if (i < 300) continue;
		if (fabsf(w) > peak) peak = fabsf(w);
		if (fabsf(w - heard[at + i]) > worst) worst = fabsf(w - heard[at + i]);
	}
	MUST(worst <= 1.0f);
	MUST(peak > 1000);
	static int16_t full[32000];
	memcpy(full, heard + at, sizeof full);
	/* paused, silent; on again */
	const int seconds = told.s.seconds;
	tracker_pause(true);
	run(40000); record(16000); run(400000);
	for (uint32_t i = 0; i < 12000; i++) MUST(!heard[i]);
	uint32_t n = 0;
	tracker_tells(out); run(5000); tracker_tells(out);
	for (int i = 0; i < 20 && (!n || told.state != TOLD_WAITS); i++) { run(5000); if ((n = tracker_tells(out))) MUST(told_read(&told, out, n)); }
	MUST(told.state == TOLD_WAITS && told.s.seconds - seconds <= 1);
	write(now, 0x1F, SLINK_LOUD); tracker_pause(false); run(40000); record(16000); run(400000);
	for (uint32_t i = 0; i < 12000; i++) MUST(!heard[i]);
	/* from its start again, half as loud */
	tracker_stop();
	for (int i = 0; i < 50 && !tracker_silent(); i++) run(1000);
	run(20000);
	write(now, 0x1F, SLINK_LOUD | 7);
	run(20000);
	record(64000);
	MUST(tracker_begin(size));
	run(1900000);
	for (at = 0; at < most && !heard[at];) at++;
	int apart = 32767;      /* (so quiet, its first samples may round to 0) */
	for (uint32_t from2 = at > 64 ? at - 64 : 0; from2 <= at; from2++) {
		int w = 0;
		for (uint32_t i = 300; i < 24000; i++) { const int d = abs(heard[from2 + i] - (int)lrint(full[i] * 0.5)); if (d > w) w = d; }
		if (w < apart) apart = w;
	}
	MUST(apart <= 1);
	write(now, 0x1F, SLINK_LOUD | SLINK_LOUDEST);
	run(20000);
	/* what isn't whole, or isn't of this request, is no news */
	uint8_t b[TOLD_MOST];
	struct told t = { .state = TOLD_PLAYS, .s = { .channels = 32 } };
	told_pack(b, &t);
	MUST(!told_read(&t, b, TOLD_HEAD) && !told_read(&t, b, 5));
	/* in the middle of a song another */
	tracker_stop();
	MUST(!tracker_begin(size));
	record(16000);
	run(30000);
	MUST(tracker_silent() && !tracker_on());
	int jump = 0;
	for (int i = 1; i < 960; i++) if (abs(heard[i] - heard[i - 1]) > jump) jump = abs(heard[i] - heard[i - 1]);
	for (int i = 700; i < 900; i++) MUST(!heard[i]);
	memset(tracker_room(), 0, 2000);
	MUST(!tracker_begin(2000) && !tracker_on() && tracker_silent());
	MUST(!backwards);
	printf("tracker: %s: %d channels, %u s, told %u times, the same sound to %.2f of 32767, peak %.0f\n", strrchr(name, '/') ? strrchr(name, '/') + 1 : name, song_channels(&shown), length / TRACKER_RATE, tellings, (double)worst, (double)peak);
	free(r);
	return 0;
}

/* ---- samples by the bus */
static uint16_t value(uint32_t k) { return (uint16_t)(1024.5 + 900 * sin(k * 0.05) + 100 * sin(k * 1.1)); }
static void dac(uint32_t a_rate, uint8_t how)
{
	request(&(struct sfile_ask){ .dac = true, .from = a_rate | (uint32_t)how << 16 });
}
static int samples(uint32_t a_rate, double crystal)
{
	const int seconds = 90;
	static uint32_t seq;
	double due;
	uint32_t k = 0;

	off = crystal;
	head = tail = 0;
	dac(a_rate, 0);
	write(now, 0x1B, 0);
	run(30000);
	const uint32_t times = a_rate >= 32000 ? 1 : a_rate >= 16000 ? 2 : a_rate >= 10667 ? 3 : 4;      /* the DAC's, for each of ours */
	MUST(player.dac == a_rate && hz == a_rate * times);
	record(a_rate * times * (uint32_t)(seconds + 2));
	due = now;
	const uint32_t late = player.late;
	for (int s = 0; s < seconds * 10; s++) {
		for (const double to = now + 100000.0; due < to; due += 1e6 / a_rate, k++) {
			const uint16_t v = value(k);
			write((uint32_t)due + (uint32_t)rand() % 10, (uint8_t)(SFILE_SAMPLE | v >> 8), (uint8_t)v);
			if (k % a_rate == 5000) { const uint32_t was = now; now = (uint32_t)due + 10; dac(a_rate, k & 1 ? SFILE_DARK : 0); now = was; }
		}
		run(100000);
		if (s == 20) MUST(player.late == late);
	}
	/* each sample once, one behind the other */
	uint32_t at = 0, i;
	while (at < most && (heard[at + times] != (int16_t)(value(1) * 32 - 32768) || heard[at + 2 * times] != (int16_t)(value(2) * 32 - 32768))) at++;
	for (i = 0; i < k - 2000; i++) {
		if (heard[at + i * times] != (int16_t)(value(i) * 32 - 32768)) break;
		for (uint32_t m = 1; m < times; m++) MUST(abs(heard[at + i * times + m] - (value(i) * 32 - 32768) - (int)m * (value(i + 1) - value(i)) * 32 / (int)times) <= 1);
	}
	MUST(i == k - 2000 && player.late == late && !events);
	const double fill = made - played;
	const int steps = trim;
	MUST(fill > PLAYER_DAC_LEAD - 150 && fill < PLAYER_DAC_LEAD + 150);
	/* half as loud, in the middle of them: 1024 and 32 * 500 above it */
	write(now, 0x1F, SLINK_LOUD | 7);
	record(4000 * times);
	for (i = 0; i < 2000; i++) write(now + (uint32_t)(i * 1e6 / a_rate), (uint8_t)(SFILE_SAMPLE | 1524 >> 8), (uint8_t)1524);
	run((uint32_t)(1900 * 1e6 / a_rate));
	MUST(player.rx.volume == 7 && heard[1800 * times] == 500 * 32 / 2);
	run(60000);
	write(now, 0x1F, SLINK_LOUD | SLINK_LOUDEST);
	const uint32_t late2 = player.late;
	/* a pause: a little later it is silent, and goes on */
	run(300000);
	record(4000); run(50000);
	for (i = 0; i < 2000; i++) MUST(!heard[i]);
	MUST(player.late == late2 && late2 == late + 1);
	/* some get lost, and anything else on the bus: nothing but samples */
	for (i = 0; i < 5000; i++) { write(now, (uint8_t)(rand() % 0x1F), (uint8_t)rand()); if (i % 20 == 19) run(500); }
	MUST(!events && player.dac == a_rate);
	/* out of it: by the request, and by the word to the SID's firmware */
	if (seq++ & 1) { dac(0, 0); run(20000); MUST(!player.dac && hz == 32000 && !events); }
	else { write(now, 0x1F, 0xFC); write(now, 0x1F, 0xF9); run(20000); MUST(!player.dac && events == SLINK_TO_SID); events = 0; }
	record(4000); run(50000);
	for (i = 1000; i < 1500; i++) MUST(!heard[i]);
	MUST(!backwards);
	printf("tracker: samples by the bus at %u Hz, the crystals %+.0f ppm apart: %u, each once, the DAC's speed %+d steps\n", a_rate, (crystal - 1) * 1e6, k, steps);
	return 0;
}

int main(int argc, char **argv)
{
	player_start(&player, ram, take, put, (uint32_t)played);
	player.rate = rate;
	player.other = tracker_samples;
	player.other_on = tracker_on;
	for (int i = 1; i < argc; i++) if (plays(argv[i])) return 1;
	if (samples(44100, 1 + 120e-6) || samples(44100, 1 - 120e-6) || samples(22050, 1) || samples(11025, 1 - 50e-6) || samples(14084, 1 + 50e-6) || samples(32000, 1 + 50e-6)) return 1;
	return argc > 1 ? plays(argv[1]) : 0;
}
