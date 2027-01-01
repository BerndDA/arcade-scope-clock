/* player.h */
#include "player.h"

#include <string.h>

#include "dac.h"

void player_start(struct player *p, uint8_t *ram, bool (*take)(struct bus_write *), void (*put)(uint32_t, int16_t, int16_t), uint32_t played)
{
	memset(p, 0, sizeof *p);
	memset(ram, 0, 0x10000);
	p->take = take;
	p->put = put;
	p->made = played + PLAYER_STEP;
	p->volume = 256;
	p->gain = 32768;
	schip_reset(&p->chip, ram);
	slink_listen(&p->rx, &p->chip);
}

static int16_t loud(struct player *p, int32_t s)
{
	s = (s * p->volume >> 8) * p->fade >> 8;
	if (s > 0x7FFF) s = 0x7FFF;
	if (s < -0x8000) s = -0x8000;
	return (int16_t)s;
}

/* All goes out here, as loud as the clock wants it: 8 ms from silent to the loudest, no clicks */
static void emit(struct player *p, int32_t l, int32_t r)
{
	const int32_t to = p->rx.volume * 32768 / SLINK_LOUDEST;
	if (p->gain < to) { p->gain += 128; if (p->gain > to) p->gain = to; }
	else if (p->gain > to) { p->gain -= 128; if (p->gain < to) p->gain = to; }
	l = (l * p->gain + 16384) >> 15;
	r = (r * p->gain + 16384) >> 15;
	const int32_t a = l < 0 ? -l : l, b = r < 0 ? -r : r;
	if (a > p->peak) p->peak = a;
	if (b > p->peak) p->peak = b;
	p->put(p->made++, (int16_t)l, (int16_t)r);
}

static void make(struct player *p, uint32_t to)
{
	int16_t s[2 * PLAYER_STEP];
	const bool sounds = p->on && p->now - p->heard < PLAYER_GONE;

	while ((int32_t)(to - p->made) > 0) {
		const uint32_t left = to - p->made, n = left < PLAYER_STEP ? left : PLAYER_STEP;

		if (p->was_other) {
			p->other(s, (int)n);
			p->fade = 0;
			for (uint32_t i = 0; i < n; i++) emit(p, s[2 * i], s[2 * i + 1]);
			continue;
		}
		schip_run(&p->chip, s, (int)n);
		for (uint32_t i = 0; i < n; i++) {
			int32_t l = s[2 * i], r = s[2 * i + 1];
			if (sounds ? p->fade < 256 : p->fade > 0) p->fade += sounds ? 1 : -1;      /* 8 ms */
			if (!p->stereo) l = r = (l + r) >> 1;
			emit(p, loud(p, l), loud(p, r));
		}
	}
}

/* Is it our protocol? Its writes count up, a SID's don't */
static void judge(struct player *p, bool gap)
{
	if (gap) {
		p->good = 0;
		p->bad += 16;
		if (p->bad > 64) { p->bad = 64; p->on = false; }
	} else {
		if (p->bad) p->bad--;
		if (p->good < 64) p->good++;
		else p->on = true;
	}
}

/* ---- Samples by the bus: each goes straight to the DAC's ring, which is the buffer between the two clocks */
static void hold(struct player *p, uint32_t to)         /* the last one, dying away: no click */
{
	while ((int32_t)(to - p->made) > 0) {
		p->dac_last -= (int16_t)(p->dac_last / 32);
		if (p->dac_last > -32 && p->dac_last < 32) p->dac_last = 0;
		emit(p, p->dac_last, p->dac_last);
	}
}

static bool dac_run(struct player *p, uint32_t now, uint32_t played, enum slink_event *event)
{
	bool did = false;

	if (p->dac != p->dac_is) {
		p->dac_is = p->dac;
		p->dac_trim = 0;
		p->dac_looked = now;
		p->dac_last = 0;
		p->dac_dry = true;
		p->made = played + PLAYER_STEP;
		p->on = false;
		p->good = p->fade = 0;
		p->heard = now - PLAYER_GONE;
		for (p->dac_times = 1; p->dac_is && p->dac_is * p->dac_times < PLAYER_DAC_SLOW && p->dac_times < 4;) p->dac_times++;
		p->rate(p->dac_is ? p->dac_is * p->dac_times : PLAYER_RATE, 0);
		if (!p->dac_is) return true;
		hold(p, played + PLAYER_DAC_LEAD);
		p->dac_fill = PLAYER_DAC_LEAD * 256;
	}
	while (p->have || (p->have = p->take(&p->next))) {
		if (p->dac != p->dac_is) return true;           /* (the request that ends it: what follows is the SNES') */
		const uint8_t adr = p->next.adr & 31;
		did = true;
		p->have = false;
		if (adr == 0x1F) {
			if (slink_heard(&p->rx, adr, p->next.val) == SLINK_TO_SID) { p->dac = 0; *event = SLINK_TO_SID; return true; }
			continue;
		}
		p->rx.last_adr = adr;           /* (its two writes must be one behind the other) */
		if ((adr & 0x18) != 8) continue;
		p->heard = now;
		p->dac_dry = false;
		if (p->made - played >= DAC_RING - 2 * PLAYER_STEP) continue;    /* full: this one is lost */
		const int32_t was = p->dac_last, step = ((adr & 7) << 8 | p->next.val) * 32 - 32768 - was, times = (int32_t)p->dac_times;
		for (int32_t i = 1; i <= times; i++) {
			p->dac_last = (int16_t)(was + step * i / times);
			emit(p, p->dac_last, p->dac_last);
		}
	}
	if ((int32_t)(p->made - played) < PLAYER_DAC_LEAST) {
		if (!p->dac_dry) p->late++;             /* (also where they end) */
		p->dac_dry = true;
		if ((int32_t)(p->made - played) < 0) p->made = played + PLAYER_STEP / 2;
		hold(p, played + PLAYER_DAC_LEAD);
		did = true;
	}
	if (now - p->dac_looked >= 10000) {     /* smoothed over 0.6 s */
		p->dac_looked = now;
		p->dac_fill += ((int32_t)(p->made - played) * 256 - p->dac_fill) / 64;
		int t = (p->dac_fill / 256 - PLAYER_DAC_LEAD) / 16;
		t = t > PLAYER_DAC_TRIM ? PLAYER_DAC_TRIM : t < -PLAYER_DAC_TRIM ? -PLAYER_DAC_TRIM : t;
		if (t != p->dac_trim) p->rate(p->dac_is * p->dac_times, p->dac_trim = t);
	}
	return did;
}

bool player_run(struct player *p, uint32_t now, uint32_t played, enum slink_event *event)
{
	*event = SLINK_NONE;
	if (p->still) { schip_reset(&p->chip, p->chip.ram); p->still = false; }
	const bool other = p->other_on && p->other_on();
	if (other ? p->dac_is && !p->dac : p->dac || p->dac_is) return dac_run(p, now, played, event);
	if (p->was_other && !other) p->made = played + PLAYER_STEP;     /* what was ahead is silence */
	p->was_other = other;
	const uint32_t until = played + (other ? PLAYER_FAR : PLAYER_LEAD);

	if ((int32_t)(until - p->made) < PLAYER_STEP) return false;
	p->now = now;
	if ((int32_t)(p->made - played) < 0) { p->late++; p->made = played + PLAYER_STEP; }
	for (;;) {
		if (!p->have && !(p->have = p->take(&p->next))) break;
		if (p->dac) {           /* what follows are samples: nothing for the SNES */
			if (!other) return true;
			p->have = false;
			continue;
		}
		int32_t age = (int32_t)(now - p->next.us);
		if (age < 0) break;     /* came just now: with the next samples */
		if (age > 100000) age = 100000;
		/* only a register's value has to be there at its sample */
		if ((p->next.adr & 0x18) == 8) make(p, until - (uint32_t)age * 32 / 1000);
		const uint32_t gaps = p->rx.gaps;
		const enum slink_event e = slink_heard(&p->rx, p->next.adr, p->next.val);
		p->have = false;
		p->heard = now;
		judge(p, p->rx.gaps != gaps);
		if (e == SLINK_TO_SID) { p->on = false; p->good = 0; *event = e; }
		if (e == SLINK_TO_BOOT && p->on) *event = e;
		if (e == SLINK_IS_RESET) p->resets++;
	}
	make(p, until);
	return true;
}
