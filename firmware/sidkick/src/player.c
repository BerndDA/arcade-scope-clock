/* player.h */
#include "player.h"

#include <string.h>

void player_start(struct player *p, uint8_t *ram, bool (*take)(struct bus_write *), void (*put)(uint32_t, int16_t, int16_t), uint32_t played)
{
	memset(p, 0, sizeof *p);
	memset(ram, 0, 0x10000);
	p->take = take;
	p->put = put;
	p->made = played + PLAYER_STEP;
	p->volume = 256;
	schip_reset(&p->chip, ram);
	slink_listen(&p->rx, &p->chip);
}

static int16_t loud(struct player *p, int32_t s)
{
	s = (s * p->volume >> 8) * p->fade >> 8;
	if (s > 0x7FFF) s = 0x7FFF;
	if (s < -0x8000) s = -0x8000;
	if (s > p->peak) p->peak = s;
	if (-s > p->peak) p->peak = -s;
	return (int16_t)s;
}

static void make(struct player *p, uint32_t to)
{
	int16_t s[2 * PLAYER_STEP];
	const bool sounds = p->on && p->now - p->heard < PLAYER_GONE;

	while ((int32_t)(to - p->made) > 0) {
		const uint32_t left = to - p->made, n = left < PLAYER_STEP ? left : PLAYER_STEP;

		schip_run(&p->chip, s, (int)n);
		for (uint32_t i = 0; i < n; i++) {
			int32_t l = s[2 * i], r = s[2 * i + 1];
			if (sounds ? p->fade < 256 : p->fade > 0) p->fade += sounds ? 1 : -1;      /* 8 ms */
			if (!p->stereo) l = r = (l + r) >> 1;
			p->put(p->made++, loud(p, l), loud(p, r));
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

bool player_run(struct player *p, uint32_t now, uint32_t played, enum slink_event *event)
{
	const uint32_t until = played + PLAYER_LEAD;

	*event = SLINK_NONE;
	if ((int32_t)(until - p->made) < PLAYER_STEP) return false;
	p->now = now;
	if ((int32_t)(p->made - played) < 0) { p->late++; p->made = played + PLAYER_STEP; }
	for (;;) {
		if (!p->have && !(p->have = p->take(&p->next))) break;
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
	}
	make(p, until);
	return true;
}
