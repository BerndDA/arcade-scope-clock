/* sound.h for a SIDKick pico that is the SNES' sound chip (../sidkick): what the game writes to its chip, and the
 * sound RAM, over the SID's bus (../common/snes/slink.h). Instead of sound.c */
#include "sound.h"

#include <string.h>

#include "slink.h"

#define FRAME_US 16639u         /* a frame, */
#define FRAME_SAMPLES 534u      /* and its samples */

static struct slink_tx link;
static struct console *of;
static sound_out out;
static uint32_t from, begins;   /* the frame's first sample; when that is due */
static bool on;
static uint8_t held;            /* voices struck and not let go */

/* Held, and still to be heard: its sample has a loop */
static uint8_t sounding(const struct console *c)
{
	uint8_t v = 0;
	for (int i = 0; i < 8; i++) {
		if (!(held >> i & 1)) continue;
		const uint8_t *const r = c->aram, *const d = r + ((c->dsp[0x5D] * 256u + c->dsp[16 * i + 4] * 4u) & 0xFFFF);
		uint32_t at = d[0] | (uint32_t)d[1] << 8;
		for (int n = 0; n < 7000 && !(r[at] & 1); n++) at = (at + 9) & 0xFFFF;
		if ((r[at] & 3) == 3) v |= (uint8_t)(1u << i);
	}
	return v;
}

static void written(struct console *c, uint32_t t, uint8_t adr, uint8_t val)
{
	if (c != of) return;
	if (adr == 0x5C) held &= (uint8_t)~val;
	if (adr == 0x4C) held |= (uint8_t)(val & ~c->dsp[0x5C]);
	if (!on) return;
	slink_dsp(&link, begins + (uint32_t)((int32_t)(t - from) * (int32_t)FRAME_US / (int32_t)FRAME_SAMPLES), adr, val);
}

void sound_start(struct console *c, sound_out o)
{
	if (on) slink_command(&link, link.last, SLINK_RESET);       /* silent */
	of = c;
	out = o;
	on = false;                 /* the next frame tells all */
	held = 0;
	con_dsp = written;
}

void sound_frame(struct console *c, uint32_t us, bool play)
{
	from = con_dsp_time(c);
	begins = us;
	if (on && !play) slink_command(&link, us, SLINK_RESET);
	if (play && !on) {
		slink_start(&link, c->aram, out, us);
		slink_all(&link, us, c->dspwrites ? c->dsp : NULL, sounding(c));
		memset(spc_dirty, 0, sizeof spc_dirty);
	}
	on = play;
	if (on) slink_frame(&link, us, FRAME_US, spc_dirty);
}
void sound_again(void) { if (on) slink_again(&link); }
void sound_end(struct console *c) { (void)c; if (on) slink_until(&link, begins + FRAME_US - 1); }
