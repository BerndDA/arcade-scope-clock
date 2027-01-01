/*
 * Sampled sound on the SID, see digi_play.h. As SID TUNES does it (tunes.c):
 * the main loop works 25 ms ahead (the radio 40) and queues each write with its due time;
 * the bus's alarm sends it at its moment (sid_bus.c). The source's samples
 * are resampled to the write rate by linear interpolation.
 *
 * The DAC mode uses the same encoder, with 256 even levels as its "chip":
 * noise shaping works as on the SID. The fine one has an encoder of its own: 2048 even levels.
 */
#include "digi_play.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pico/stdlib.h"
#include "settings.h"
#include "sfile.h"
#include "sid_bus.h"
#include "sound.h"
#include "viewer.h"

#define PAL_HZ    985248
#define LEAD_US   25000   /* the samples queued ahead, unless the source asks for more */
#define SETTLE_US 30000   /* after the setup: the envelopes at their sustain */
#define BEHIND_US 10000   /* further behind (a slow frame): skip ahead */
#define AGAIN_US  500000  /* the fine one is told its rate again: whatever happened to it, it goes on */
#define DEAF_US   1500000 /* it doesn't say that it takes samples */
#define SRC_MAX   512     /* source samples fetched at a time */

static bool on, dac;
/* fine: waits until the SIDKick is up, then told its rate at told_us */
static bool fine, ready, was_snes, lit;
static bool cant;       /* it didn't take them */
static uint32_t told_us, heard_us;
static float fe1, fe2;
static int fine_order;
static struct digi_opts fine_opts;
static struct digi enc, venc;   /* venc: the viewer's, in the DAC mode */
static struct digi_chip dac_chip;
static digi_source src;
static void (*stop_cb)(void);
static uint32_t rate, lead, t0, i;   /* writes since t0 */
static uint32_t wdue;
static struct digi_stats stats;
static uint32_t last_update;

/* The resampler: the source between s0 and s1, at phase 0..1 */
static float sbuf[SRC_MAX];
static int s_n, s_at;
static uint32_t s_hz;
static float s0, s1, phase, step;
static bool s_end;

bool digi_playing(void) { return on; }
bool digi_fine(void) { return sid_bus_wired() && (!cant || sid_bus_more()); }

static void __not_in_flash_func(bus)(uint8_t reg, uint8_t val) { sid_bus_queue(wdue, reg, val); }
static void view(uint8_t reg, uint8_t val) { viewer_sid(wdue, reg, val, PAL_HZ); }

static void write(uint8_t reg, uint8_t val)
{
	bus(reg, val);
	view(reg, val);
}

/* Write k's time: whole seconds and the rest, 32 bits and float only (a 64-bit division is a
 * library call from the flash) */
static uint32_t __not_in_flash_func(due_of)(uint32_t k)
{
	uint32_t s = k / rate, r = k % rate;

	return t0 + s * 1000000u + (uint32_t)((float)r * (1e6f / (float)rate));
}

uint32_t __not_in_flash_func(digi_due_us)(void) { return due_of(i); }

/* So many samples a second from now on, 0: no more */
static void tell(uint32_t hz)
{
	uint8_t b[32];
	const struct sfile_ask a = {.dac = true, .from = sfile_sounds(0, 0, 0) | hz | (uint32_t)(sid_bus_dac_lit() ? 0 : SFILE_DARK) << 16};
	const uint32_t n = sfile_request(b, &a);

	for (uint32_t k = 0; k < n; k++) bus(SID_BUS_CMD | (k ? SFILE_MORE : SFILE_BEGIN), b[k]);
	bus(SID_BUS_CMD | 0x1B, 0);     /* (should it not have heard it: nothing half told for the SNES' sound chip) */
	told_us = time_us_32();
	lit = sid_bus_dac_lit();
}
static void fine_ends(void)
{
	if (!fine) return;
	fine = false;
	if (sid_bus_up()) {
		sid_bus_flush();
		wdue = time_us_32();
		tell(0);
	}
	if (!was_snes) sid_bus_snes(false);
	else sid_bus_does(SID_BUS_CHIP);
}

/* Every pass: may samples go to it? */
static bool fine_goes(void)
{
	const uint32_t now = time_us_32();
	struct sback b;

	if (!sid_bus_up()) { ready = false; return false; }
	wdue = now;
	if (!ready) {
		ready = true;
		sid_bus_flush();
		tell(rate);
		heard_us = now;
		wdue = t0 = now + 1000;
		i = 0;
		last_update = now;
	}
	if (sid_bus_back(&b) && b.dac) heard_us = now;
	if (now - heard_us < DEAF_US) return true;
	printf("digi: the SIDKick takes no samples in our way (make update in firmware/sidkick): by its own DAC mode\n");
	struct digi_opts o = fine_opts;
	void (*const cb)(void) = stop_cb;
	stop_cb = NULL;
	o.fine = was_snes = false;      /* (not as the SNES' sound chip, whoever wanted that) */
	o.order = 0;
	cant = true;
	digi_play(src, &o, cb);
	return false;
}

/* x: -1..1, to 11 bits */
static void fine_sample(float x)
{
	float w = 1024.0f + 1023.0f * x;

	if (fine_order == 1) w -= fe1;
	else if (fine_order == 2) w -= 2.0f * fe1 - fe2;
	int v = (int)(w + 0.5f);
	v = w < 0.0f ? 0 : v > 2047 ? 2047 : v;
	float e = (float)v - w;
	e = e > 1.0f ? 1.0f : e < -1.0f ? -1.0f : e;
	fe2 = fe1;
	fe1 = e;
	bus((uint8_t)(SID_BUS_CMD | SFILE_SAMPLE | v >> 8), (uint8_t)v);
}

void digi_stop(void)
{
	if (!on) return;
	on = false;
	if (fine) fine_ends();
	else sid_bus_flush();   /* due times never go back: the sounds start from an empty queue; out of the DAC mode */
	viewer_sid_reset();
	sound_resume();
	void (*cb)(void) = stop_cb;
	stop_cb = NULL;
	if (cb) cb();
}

bool digi_opts_parse(struct digi_opts *o, const char *args)
{
	char buf[48];
	int khz = -1, order = -1;

	o->lead_us = LEAD_US;
	o->dark = o->fine = false;
	o->chip = settings.sid8580 ? &digi_sim8580 : &digi_sim6581;
#ifdef SID_KICK
	o->dac = true;   /* the SIDKick: its DAC by default, far less noise ("sid" for the SID's digis) */
#else
	o->dac = false;
#endif
	strncpy(buf, args, sizeof buf - 1);
	buf[sizeof buf - 1] = 0;
	for (char *t = strtok(buf, " "); t; t = strtok(NULL, " ")) {
		if (!strcmp(t, "6581")) o->chip = &digi_sim6581;
		else if (!strcmp(t, "8580")) o->chip = &digi_sim8580;
		else if (t[0] == 's' && t[1] >= '0' && t[1] <= '2' && !t[2]) order = t[1] - '0';
		else if (!strcmp(t, "16") || !strcmp(t, "22") || !strcmp(t, "32") || !strcmp(t, "44")) khz = atoi(t);
#ifdef SID_KICK
		else if (!strcmp(t, "dac")) o->dac = true;
		else if (!strcmp(t, "fine")) o->dac = o->fine = true;
		else if (!strcmp(t, "sid")) o->dac = o->fine = false;
#endif
		else return false;
	}
	/* The defaults, by ear: the SID's 16 levels at 32 kHz with second-order noise shaping;
	 * the SIDKick's 8-bit DAC at 44.1 kHz (the MP3's rate) without, as its noise is low already */
	if (khz < 0) khz = o->dac ? 44 : 32;
	o->order = order >= 0 ? order : o->fine ? 1 : o->dac ? 0 : khz == 16 ? 1 : 2;
	o->rate = khz == 22 ? 22050 : khz == 44 ? 44100 : (uint32_t)khz * 1000;   /* 44: the MP3's own rate, no resampling */
	return true;
}

const char *digi_opts_name(const struct digi_opts *o)
{
	return o->fine ? "the SIDKick's DAC, 11 bits" : o->dac ? "the SIDKick's DAC, 8 bits" : o->chip->name;
}

void digi_play(digi_source source, const struct digi_opts *o, void (*on_stop)(void))
{
	digi_stop();
	sound_pause();
	sid_bus_flush();
	viewer_sid_reset();
	wdue = time_us_32();
	dac = o->dac;
	fine = o->fine && digi_fine();
	if (fine) {
		fine_opts = *o;
		fine_order = o->order;
		fe1 = fe2 = 0.0f;
		ready = false;
		was_snes = sid_bus_is_snes();
		sid_bus_dac_led(!o->dark);
		sid_bus_snes(true);
		sid_bus_does(SID_BUS_SAMPLES);
		digi_setup(o->chip, view);
		digi_begin(&venc, o->chip, o->order);
	} else if (dac) {
		if (!dac_chip.n) {
			dac_chip.name = "DAC";
			dac_chip.n = 256;
			for (int k = 0; k < 256; k++) {
				dac_chip.d418[k] = (uint8_t)k;
				dac_chip.level[k] = (float)k / 255.0f;
			}
		}
		sid_bus_dac_led(!o->dark);
		bus(SID_BUS_CMD | 0x1F, 0xFC);   /* the DAC mode, mono: $D418 the sample */
		bus(0x18, 0x80);                 /* the middle */
		digi_setup(o->chip, view);
		digi_begin(&enc, &dac_chip, o->order);
		digi_begin(&venc, o->chip, o->order);
	} else {
		sid_bus_model(o->chip == &digi_sim8580);   /* the SIDKick: the chip the levels are for */
		digi_setup(o->chip, write);
		digi_begin(&enc, o->chip, o->order);
	}
	src = source;
	stop_cb = on_stop;
	rate = o->rate;
	lead = o->lead_us;
	t0 = wdue + SETTLE_US;
	i = 0;
	stats = (struct digi_stats){0};
	last_update = wdue;
	s_n = s_at = 0;
	s_hz = 0;
	s0 = s1 = phase = step = 0.0f;
	s_end = false;
	on = true;
}

void digi_get_stats(struct digi_stats *st)
{
	*st = stats;
	stats = (struct digi_stats){0};
}

/* The next source sample; silence while it has none */
static float __not_in_flash_func(next_src)(void)
{
	if (s_at >= s_n && !s_end) {
		uint32_t hz = s_hz;
		int n = src(sbuf, SRC_MAX, &hz);
		if (n < 0) s_end = true;
		s_n = n > 0 ? n : 0;
		s_at = 0;
		if (n > 0 && hz != s_hz) {
			s_hz = hz;
			step = (float)hz / (float)rate;
		}
	}
	return s_at < s_n ? sbuf[s_at++] : 0.0f;
}

void __not_in_flash_func(digi_update)(void)
{
	if (!on || (fine && !fine_goes())) return;
	uint32_t now = time_us_32(), until = now + lead;
	int32_t dry = (int32_t)(now - due_of(i));

	if (now - last_update > stats.apart_max) stats.apart_max = now - last_update;
	last_update = now;
	if (dry > 0) {
		stats.gaps++;
		stats.gap_us += (uint32_t)dry;
	}

	if (dry > BEHIND_US) {   /* behind: on from now, not a burst */
		uint32_t us = now - t0, k = us / 1000000u * rate + (uint32_t)((float)(us % 1000000u) * ((float)rate / 1e6f));
		i = k > i ? k : i;
	}
	const float loud = fine && settings.sound_off ? 0.0f : (float)(fine ? sid_bus_gain() : sid_bus_volume()) / SID_BUS_LOUDEST;   /* (the SID's own, and mostly the fine one's: by the SIDKick) */
	for (;; i++) {
		uint32_t due = due_of(i);
		if ((int32_t)(due - until) > 0) return;
		if (step <= 0.0f) {   /* no source sample yet: its rate is unknown */
			s1 = next_src();
			if (step <= 0.0f) phase = 0.0f;
		} else {
			phase += step;
			while (phase >= 1.0f) {
				phase -= 1.0f;
				s0 = s1;
				s1 = next_src();
			}
		}
		if (s_end && s_at >= s_n) {
			digi_stop();
			return;
		}
		wdue = due;
		float x = s0 + (s1 - s0) * phase;
		if (fine) {
			if ((int32_t)(now - told_us) > AGAIN_US || lit != sid_bus_dac_lit()) tell(rate);
			fine_sample(x * loud);
			if (viewer_on()) view(0x18, digi_next(&venc, x));
		} else if (dac) {
			bus(0x18, digi_next(&enc, x * loud));
			if (viewer_on()) view(0x18, digi_next(&venc, x));   /* the viewer's SID: no DAC mode */
		} else {
			write(0x18, digi_next(&enc, x));
		}
	}
}

/* ---- @digi: the test clip, if it is in the build (make flash CLIP=1) */

#ifdef WITH_CLIP
#define CLIP_HZ 16000
extern const int16_t digi_clip[];
extern const uint8_t digi_clip_end[];
static uint32_t clip_at;

static int clip_read(float *buf, int max, uint32_t *hz)
{
	uint32_t n = (uint32_t)((digi_clip_end - (const uint8_t *)digi_clip) / 2);
	int k = 0;

	*hz = CLIP_HZ;
	if (clip_at >= n) return -1;
	while (k < max && clip_at < n) buf[k++] = (float)digi_clip[clip_at++] * (1.0f / 32768.0f);
	return k;
}

static void clip_done(void) { printf("digi: stopped\n"); }
#endif

void digi_command(const char *args)
{
	if (on) {
		digi_stop();
		return;
	}
#ifndef WITH_CLIP
	(void)args;
	printf("digi: the test clip isn't in this build (make flash CLIP=1)\n");
#else
	struct digi_opts o;

	if (!digi_opts_parse(&o, args)) {
#ifdef SID_KICK
		printf("digi: [6581|8580] [16|22|32|44] [s0|s1|s2] [dac|fine|sid]\n");
#else
		printf("digi: [6581|8580] [16|22|32|44] [s0|s1|s2]\n");
#endif
		return;
	}
	clip_at = 0;
	digi_play(clip_read, &o, clip_done);
	printf("digi: the test clip at %lu Hz, %s, noise shaping %d (@digi stops)\n",
	       (unsigned long)o.rate, digi_opts_name(&o), o.order);
#endif
}
