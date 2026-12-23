/* sound.h */
#include "sound.h"

#include <stdlib.h>

#include "sdsp.h"
#include "smksid.h"

#define EVERY 160               /* the chip's samples in a tick: 200 a second */
#define FRAME_US 16639u         /* a frame, */
#define FRAME_SAMPLES 534u      /* and its samples */

static struct sdsp chip;
static struct console *of;
static sound_out out;
static uint32_t next, from, begins, last;   /* the next tick, the frame's first sample; when that is due, the last write */
static uint8_t keyed;
static bool on;

static void emit(void *ctx, uint32_t us, uint8_t reg, uint8_t val)
{
	us += *(const uint32_t *)ctx;
	if ((int32_t)(us - last) < 0) us = last;
	last = us;
	out(us, reg, val);
}

static void ticks(uint32_t t)
{
	while ((int32_t)(t - next) >= 0) {
		struct smk_sound s = { .keyed = keyed, .at = next };
		const uint32_t due = begins + (uint32_t)((int32_t)(next - from) * (int32_t)FRAME_US / (int32_t)FRAME_SAMPLES);

		sdsp_run(&chip, next);
		keyed = 0;
		next += EVERY;
		if (!on) continue;
		for (int i = 0; i < 8; i++) {
			const uint8_t *const r = chip.reg + 16 * i;
			s.v[i].sample = r[4];
			s.v[i].pitch = (uint16_t)((r[2] | r[3] << 8) & 0x3FFF);
			s.v[i].gain = sdsp_mute(&chip) ? 0 : (uint16_t)chip.v[i].gain;
			s.v[i].vol = (uint8_t)((abs((int8_t)r[0]) + abs((int8_t)r[1])) / 2);
		}
		smk_sid_tick(&s, emit, (void *)&due);
	}
}

static void written(struct console *c, uint32_t t, uint8_t adr, uint8_t val)
{
	if (c != of) return;
	ticks(t);
	if (adr == 0x4C) keyed |= val;
	sdsp_write(&chip, t, adr, val);
}

static void silence(void)
{
	static const uint8_t gates[3] = { 4, 11, 18 };
	for (int i = 0; i < 3; i++) out(last, gates[i], 0);
	smk_sid_reset();
}

void sound_start(struct console *c, sound_out o)
{
	of = c;
	out = o;
	keyed = 0;
	next = EVERY;
	sdsp_reset(&chip, c->aram);
	smk_sid_reset();
	con_dsp = written;
}
void sound_frame(struct console *c, uint32_t us, bool play)
{
	from = con_dsp_time(c);
	begins = us;
	if ((int32_t)(us - last) > 0) last = us;
	if (on && !play) silence();
	on = play;
}
void sound_end(struct console *c) { ticks(con_dsp_time(c)); }
