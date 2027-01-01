/* src/sidplay.c with what the clock says to it (../controller/src/sound/sid_bus.c), on the Mac: the samples of a tune beside the SID told
 * directly, its model, volume, LED, samples of 8 bits, the words; and a processor that is held up */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sidchip.h"
#include "sidplay.h"

#define HZ256 (44100 * 256)
static struct bus_write q[20000];
static uint32_t head, tail, now = 0xFFFF0000u, t0;      /* (the time runs over) */
static int16_t out[1 << 20];
static uint32_t puts_, last_at, ends, bad;
static bool take(struct bus_write *w) { if (head == tail || (int32_t)(q[head].us - now) > 0) return false; *w = q[head++]; return true; }
static void put(uint32_t at, int16_t l, int16_t r) { if (l != r) bad++; out[at & 0xFFFFF] = l; last_at = at; puts_++; }
static uint32_t played(void) { return (uint32_t)((uint64_t)(uint32_t)(now - t0) * 44100 / 1000000); }
static void say(uint32_t us, uint8_t adr, uint8_t val) { q[tail++] = (struct bus_write){ us, adr, val }; }
static struct sidplay s;
static enum sidplay_event event;
static void until(uint32_t us)
{
	while ((int32_t)(us - now) > 0) {
		enum sidplay_event e;
		while (sidplay_run(&s, now, played(), &e)) if (e) event = e;
		if (e) event = e;
		now += 7;
	}
}
#define IS(x) do { if (!(x)) { printf("sidplay: line %d: %s isn't so\n", __LINE__, #x); ends = 1; } } while (0)
static void model(uint32_t us, uint8_t type, int volume)
{
	say(us, 0x1F, 0xFF); say(us + 6, 0x1E, 0); say(us + 12, 0x1D, type);
	if (volume >= 0) { say(us + 18, 0x1D, 12); say(us + 24, 0x1D, 1); say(us + 30, 0x1D, (uint8_t)volume); }
	say(us + 36, 0x1D, 0xFE);
}
static int loudest(uint32_t from, uint32_t n) { int m = 0; for (uint32_t i = 0; i < n; i++) { const int a = abs(out[(from + i) & 0xFFFFF]); if (a > m) m = a; } return m; }

int main(void)
{
	t0 = now;
	s.take = take; s.put = put; s.volume = 14;
	sidplay_start(&s, now, played(), HZ256);
	/* a model and a volume, as at the start of a tune; the same with the other */
	for (int type = 1; type >= 0; type--) {
		model(now + 100, (uint8_t)type, 14);
		until(now + 12000);
		IS(s.is8580 == type && s.volume == 14 && !s.config);
	}
	/* a tune: the same as the SID told directly */
	sidplay_start(&s, now, played(), HZ256);
	const uint32_t begin = s.cycle, at = s.made;
	static struct bus_write w[4000];
	uint32_t n = 0;
	srand(1);
	for (uint32_t t = 2000; t < 900000 && n < 4000; t += 20 + (uint32_t)rand() % 400) {
		const uint8_t a = (uint8_t)(rand() % 25);
		w[n++] = (struct bus_write){ begin + t, a, a == 24 ? 0x1F : (uint8_t)rand() };
	}
	head = tail = 0;
	for (uint32_t i = 0; i < n; i++) q[tail++] = w[i];
	until(now + 950000);
	IS(s.late == 0);
	static int16_t ours[40000];
	for (int i = 0; i < 40000; i++) ours[i] = out[(at + (uint32_t)i) & 0xFFFFF];
	sidchip_start(true);
	uint32_t c = begin, k = 0;
	uint64_t due = (uint64_t)begin << 32;
	int most = 0, loud = 0;
	for (int i = 0; i < 40000; i++) {
		due += s.each;
		while (c != (uint32_t)(due >> 32)) {
			while (k < n && (int32_t)(w[k].us - c) <= 0) { sidchip_write(w[k].adr, w[k].val); k++; }
			int32_t d = (int32_t)((uint32_t)(due >> 32) - c);
			if (d > SIDPLAY_STEP) d = SIDPLAY_STEP;
			if (k < n && d > (int32_t)(w[k].us - c)) d = (int32_t)(w[k].us - c);
			sidchip_run(d); c += (uint32_t)d;
		}
		const int v = sidchip_sample() * 196 / 210;
		if (abs(v) > loud) loud = abs(v);
		if (i > 300 && abs(v - ours[i]) > most) most = abs(v - ours[i]);
	}
	IS(most <= 2 && loud > 3000);
	/* held up for 3 ms, it catches up, and its samples keep their places */
	const uint32_t place = s.made - played();
	now += 3000;
	until(now + 20000);
	IS(s.made - played() - place + 1 <= 2);
	IS(s.late > 0 && s.late < 200);
	now += 100000;          /* and for long: it goes on from there */
	until(now + 20000);
	IS(s.made - played() > 30 && s.made - played() < 120);
	/* the volume alone, and in the config mode */
	say(now + 10, 0x1F, 0xA0 | 5); until(now + 1000); IS(s.volume == 5);
	model(now + 10, 1, 0); until(now + 12000); IS(s.volume == 0);
	say(now + 10, 0x18, 0x0F); until(now + 30000); IS(loudest(s.made - 200, 200) == 0);
	say(now + 10, 0x1F, 0xAE); until(now + 1000); IS(s.volume == 14);
	/* the LED dark, as send_led() says it */
	static const uint8_t config[] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0x01, 0, 0x34, 0, 0, 0x37, 0xAA, 0, 0x01, 0x0A, 0xA0};
	for (int on = 0; on < 2; on++) {
		uint32_t t = now + 10;
		say(t, 0x1F, 0xFF); say(t += 6, 0x1E, 224 + 31);
		for (uint32_t i = 0; i < sizeof config; i++) say(t += 6, 0x1D, config[i]);
		say(t += 6, 0x1D, (uint8_t)on); say(t += 6, 0x1F, 0);
		until(now + 2000);
		IS(s.dark == !on && !s.config && s.volume == 14 && s.is8580);
	}
	/* samples, then the SID again */
	say(now + 10, 0x1F, 0xFC);
	for (uint32_t i = 0; i < 400; i++) say(now + 50 + i * 50, 0x18, i & 16 ? 192 : 64);
	until(now + 20000); IS(s.samples && loudest(s.made - 200, 200) > 14000);
	say(now + 10, 0x1F, 0xF9); until(now + 12000); IS(!s.samples && loudest(s.made - 100, 100) < 200);
	/* the other firmware's calls: the chip anew, then the word, a letter each half millisecond */
	IS(event == SIDPLAY_NONE);
	for (int which = 0; which < 3; which++) {
		say(now + 10, 0x1F, 0xFF); say(now + 16, 0x1F, 0xFB);
		for (uint32_t i = 0; i < 8; i++) say(now + 500 + i * 500, (uint8_t)(0x19 + i % 4), (uint8_t)(which == 2 ? "OWNS" : which ? "UPDT" : "SNES")[i % 4]);
		event = SIDPLAY_NONE; until(now + 2450);
		IS(event == (which ? SIDPLAY_ANEW : SIDPLAY_TO_SNES));
		until(now + 30000);
	}
	IS(!bad);
	printf(ends ? "sidplay: wrong\n" : "sidplay: a tune to %d of 32768 (loudest %d), models, volume, LED, samples, words, held up: right\n", most, loud);
	return (int)ends;
}
