/* make check: the arranger, the file reader and the BLE parser */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "midi_ble.h"
#include "midi_sid.h"
#include "smf.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static uint8_t regs[25];
static int writes, gates[3], t_now, gate_at[3];
static void w(uint8_t r, uint8_t v)
{
	if (r % 7 == 4 && r < 21 && (v & 1) && !(regs[r] & 1)) { gates[r / 7]++; gate_at[r / 7] = t_now; }
	regs[r] = v;
	writes++;
}
static void ticks(int n) { while (n--) { ms_tick(); t_now++; } }
static void fresh(void)
{
	memset(regs, 0, sizeof regs);
	ms_init(w, 1000000);
	memset(gates, 0, sizeof gates);
	t_now = 0;
}
static int freq(int v) { return regs[v * 7] | regs[v * 7 + 1] << 8; }
static int want(float hz) { return (int)(hz * 16.777216f); }

static struct { uint32_t due; uint8_t st, a, b; } got[64];
static int n_got;
static void take(uint32_t due, uint8_t st, uint8_t a, uint8_t b)
{
	if (n_got < 64) { got[n_got].due = due; got[n_got].st = st; got[n_got].a = a; got[n_got++].b = b; }
}
#define PKT(now, ...) do { const uint8_t p[] = {__VA_ARGS__}; mb_packet(p, sizeof p, now, take); } while (0)

int main(void)
{
	/* One note: voice 1, its pitch, MS_DELAY ticks later, silent after it */
	fresh();
	CHECK(ms_idle(), "not idle at the start");
	ms_midi(0x90, 69, 100);
	ticks(MS_DELAY);
	CHECK(gates[0] == 0 && !ms_idle(), "too early");
	ticks(1);
	CHECK(gates[0] == 1 && abs(freq(0) - want(440)) < 3, "A4: %d gates, %d", gates[0], freq(0));
	CHECK(!(regs[11] & 1) && !(regs[18] & 1), "other voices play");
	ms_midi(0x80, 69, 0);
	ticks(30);
	CHECK(!(regs[4] & 1) && ms_idle(), "hangs");

	/* The same note again and again: an attack each, the voice silenced before */
	fresh();
	for (int i = 0; i < 8; i++) {
		ms_midi(0x90, 72, 90); ticks(20);
		ms_midi(0x80, 72, 0); ms_midi(0x90, 72, 90); ms_midi(0x80, 72, 0);
		if (i == 4) CHECK(gates[0] >= 4, "%d attacks", gates[0]);
	}
	CHECK(gates[0] >= 7, "%d attacks of a repeated note", gates[0]);

	/* Melody, chords, bass: each in its place */
	fresh();
	ms_midi(0xC0, 73, 0); ms_midi(0xC1, 0, 0); ms_midi(0xC2, 33, 0);
	ms_midi(0x91, 60, 80); ms_midi(0x91, 64, 80); ms_midi(0x91, 67, 80);
	ms_midi(0x92, 36, 100);
	ms_midi(0x90, 79, 100);
	ticks(MS_DELAY + 1);
	int seen[128] = {0};
	for (int i = 0; i < 40; i++) {
		ticks(1);
		CHECK(ms_voice_note(0) == 79 && ms_voice_note(2) == 36, "voices %d %d", ms_voice_note(0), ms_voice_note(2));
		if (ms_voice_note(1) >= 0) seen[ms_voice_note(1)]++;
	}
	CHECK(seen[60] && seen[64] && seen[67], "the chord: %d %d %d", seen[60], seen[64], seen[67]);
	/* a rest in the melody: the chord stays where it is */
	ms_midi(0x80, 79, 0);
	ticks(30);
	CHECK(ms_voice_note(0) == -1 && gates[1] == 1, "the rest is filled with %d, %d harmony attacks", ms_voice_note(0), gates[1]);
	/* a note of the chord ends: no new attack */
	ms_midi(0x81, 60, 0);
	ticks(30);
	CHECK(gates[1] == 1, "the chord starts again");

	/* Drums interrupt the bass, and it comes back */
	int g = gates[2];
	ms_midi(0x99, 38, 120); ms_midi(0x99, 42, 120);
	ticks(MS_DELAY + 2);
	CHECK(ms_voice_note(2) == -2, "no drum");
	ticks(30);
	CHECK(ms_voice_note(2) == 36 && gates[2] >= g + 2, "the bass doesn't come back: %d", ms_voice_note(2));
	ms_stop();
	ticks(40);
	CHECK(ms_idle() && !((regs[4] | regs[11] | regs[18]) & 1), "not silent after stop");

	/* Bend and pedal */
	fresh();
	ms_midi(0xC0, 80, 0);
	ms_midi(0xE0, 127, 127);
	ms_midi(0xB0, 64, 127);
	ms_midi(0x90, 69, 100);
	ticks(2);
	ms_midi(0x80, 69, 0);
	ticks(20);
	CHECK(abs(freq(0) - want(493.9f)) < 8, "bent up two: %d, %d", freq(0), want(493.9f));
	ms_midi(0xB0, 64, 0);
	ticks(20);
	CHECK(ms_idle(), "the pedal holds");

	/* The SID lent out between two notes: the instrument is still there */
	fresh();
	ms_midi(0xC0, 81, 0);
	ticks(1000);
	ms_resume();
	ms_midi(0x90, 69, 100);
	ticks(MS_DELAY + 1);
	CHECK(regs[4] == 0x21 && regs[24] == 15, "the sawtooth is gone: %02x", regs[4]);

	/* Random messages: no crash (sanitizers), and silent at the end */
	fresh();
	srand(1);
	for (int i = 0; i < 300000; i++) {
		ms_midi((uint8_t)(0x80 + rand() % 0x70), (uint8_t)rand(), (uint8_t)rand());
		if (i % 3 == 0) ticks(1);
	}
	ms_stop();
	ticks(60);
	CHECK(ms_idle(), "not idle after noise");

	/* BLE: one message, running status with and without a time stamp, a clock inside, sysex over two packets */
	mb_reset();
	PKT(1000000, 0x80, 0x8A, 0x90, 60, 100, 64, 100, 0x8C, 67, 100, 0x8D, 0xF8, 0x8E, 0x80, 60, 0);
	CHECK(n_got == 4 && got[0].a == 60 && got[1].a == 64 && got[2].a == 67 && got[2].st == 0x90 && got[3].st == 0x80, "%d messages", n_got);
	CHECK(got[0].due == 1000000 + MB_JITTER_US && got[2].due - got[0].due <= 2000, "times");
	n_got = 0;
	PKT(1010000, 0x80, 0x94, 0xF0, 1, 2, 3);
	PKT(1020000, 0x80, 4, 5, 0x9E, 0xF7, 0x9E, 0xC3, 12);
	CHECK(n_got == 1 && got[0].st == 0xC3 && got[0].a == 12, "after a sysex: %d", n_got);

	/* Jitter: sent every 20 ms, received up to 25 ms late: played every 20 ms, across the 13-bit wrap */
	mb_reset();
	n_got = 0;
	uint32_t worst = 0, prev = 0;
	for (int i = 0; i < 1000; i++) {
		uint32_t ts = (uint32_t)(8000 + i * 20) & 0x1FFF;
		n_got = 0;
		PKT(5000000u + (uint32_t)i * 20000 + (uint32_t)(i * 7919 % 25) * 1000,
		    (uint8_t)(0x80 | ts >> 7), (uint8_t)(0x80 | (ts & 127)), 0x90, 60, 100);
		if (i > 100) {
			uint32_t d = got[0].due - prev, e = d > 20000 ? d - 20000 : 20000 - d;
			if (e > worst) worst = e;
		}
		prev = got[0].due;
	}
	CHECK(worst < 1500, "jitter left: %u us", worst);
	/* ten minutes of silence, then it goes on at once */
	n_got = 0;
	PKT(700000000u, 0x85, 0x85, 0x90, 60, 100);
	CHECK(n_got == 1 && got[0].due - 700000000u <= MB_JITTER_US, "after a pause: %u", got[0].due - 700000000u);
	for (int i = 0; i < 200000; i++) {
		uint8_t p[40];
		int n = rand() % 40;
		for (int k = 0; k < n; k++) p[k] = (uint8_t)rand();
		mb_packet(p, n, (uint32_t)rand(), take);
	}

	/* A file: two tracks, a tempo change, running status */
	static const uint8_t mid[] = {'M','T','h','d',0,0,0,6,0,1,0,2,0,96,
		'M','T','r','k',0,0,0,18, 0,0xFF,0x51,3,0x07,0xA1,0x20, 96,0xFF,0x51,3,0x03,0xD0,0x90, 0,0xFF,0x2F,0,
		'M','T','r','k',0,0,0,15, 0,0x90,60,100, 96,60,0, 96,64,100, 0,0xFF,0x2F,0, 0};
	int n;
	struct smf_event *e = smf_read(mid, sizeof mid, &n);
	CHECK(e && n == 3 && e[1].us == 500000 && e[2].us == 750000 && e[2].d1 == 64, "file: %d events", n);
	free(e);

	printf(fails ? "%d failures\n" : "midi: all checks passed\n", fails);
	return fails != 0;
}
