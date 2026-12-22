/* VECTREX, see vectrex_scene.h */
#include "vectrex_scene.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "beam.h"
#include "c64.h"   /* C64_OUT_CLOCK_HZ */
#include "digi_play.h"
#include "hardware/sync.h"
#include "mode.h"
#include "pico/stdlib.h"
#include "settings.h"
#include "sid_bus.h"
#include "sound.h"
#include "store.h"
#include "ay2sid.h"
#include "vectrex.h"
#include "viewer.h"

#define BIOS_SIZE 0x2000
#define CART_MAX 0x8000              /* a larger one is read from the flash */
#define LINES_MAX (0x4000 / 2 / (int)sizeof(struct vx_line))   /* a frame's */

#define AUDIO_HZ 22050
#define RING 4096                    /* samples, a power of two: 186 ms */
#define LEAD 1323                    /* the samples start 60 ms behind */
#define LEAD_US 30000                /* the SID writes so far behind the emulator: a frame may take 26 ms */
#define LEAD_MIN 22000               /* less: the next frame's writes would be late, start anew */
#define FRAME_US 20000
#define DAC_DIGI 40                  /* the DAC changes on the sound line in a frame: the game plays samples */
#define BRIGHT 2.5f                  /* beam time per length against the clock's other shapes */

/* The sound: the AY's register writes as SID writes (ay2sid), or, once a game plays samples through the DAC,
 * the samples (the AY and the DAC) as a digi, as the radio's */
enum snd { SND_OFF, SND_SID, SND_DIGI };
static enum snd snd;
static bool dac_digi;                /* the game has played samples: the digi from now on */
static struct ay2sid ay;
static uint64_t start_us;            /* when this frame's SID writes begin */
static uint32_t frame_c0;            /* the cycle it begins with */
static bool hushed;                  /* the SID quiet behind the menu */

static int chosen;
static struct vx_stats last;          /* as of the last statistics */
static bool entered, silent, sound_on, waiting;
static volatile uint32_t gaps, full;   /* the sound ran dry / found the ring full, for the statistics */

/* In the modes' shared RAM */
static uint8_t bios_ram[BIOS_SIZE] MODE_VAR(vectrex), cart_ram[CART_MAX] MODE_VAR(vectrex);
static struct vx_line lines[2 * LINES_MAX] MODE_VAR(vectrex);
static int16_t ring[RING] MODE_VAR(vectrex);   /* the samples: only for a game with some */

static volatile uint32_t r_head, r_tail;
static struct { uint32_t n, sum, max, over, lines, lines_max, dropped, held; } took;

static const uint8_t *bios(void)
{
	const struct store_file *f = store_find("bios/vectrex");
	return f && f->size == BIOS_SIZE ? store_data(f) : NULL;
}

bool vectrex_there(void) { return bios() != NULL; }

/* 0: the BIOS alone */
int vectrex_cart_count(void) { return vectrex_there() ? 1 + store_count("vectrex/") : 0; }

const char *vectrex_cart_name_at(int i)
{
	if (i < 0 || i >= vectrex_cart_count()) return "";
	return i ? store_label(store_nth("vectrex/", i - 1)) : "MINE STORM";
}

const char *vectrex_cart_name(void)
{
	const int n = vectrex_cart_count();
	return n ? vectrex_cart_name_at(chosen % n) : "NO ROMS";
}

void vectrex_cart_set(int i)
{
	if (i >= 0 && i < vectrex_cart_count()) chosen = i;
}

void vectrex_cart_step(int dir)
{
	const int n = vectrex_cart_count();
	if (n) chosen = ((chosen + dir) % n + n) % n;
}

/* digi_play's source: the samples the frames left, from LEAD behind on */
static int sound_read(float *buf, int max, uint32_t *hz)
{
	*hz = AUDIO_HZ;
	if (!entered) return -1;
	uint32_t have = r_head - r_tail;
	if (waiting) {
		if (have < LEAD) return 0;
		waiting = false;
	}
	int n = 0;
	for (; n < max && r_tail != r_head; n++) buf[n] = (float)ring[r_tail++ & (RING - 1)] * (1.0f / 32768.0f);
	if (!n) {                            /* ran dry (a slow frame): wait for the lead again */
		waiting = true;
		gaps++;
	}
	return n;
}

static void sound_stopped(void) { sound_on = false; }

static void digi_start(void)
{
	if (sound_on) return;
	vx_audio_synth(true);
	struct digi_opts o;
	digi_opts_parse(&o, "22");           /* as many writes as samples */
	r_head = r_tail = 0;
	waiting = true;
	digi_play(sound_read, &o, sound_stopped);
	sound_on = true;
	snd = SND_DIGI;
	printf("vectrex: sound as samples, on %s at %lu Hz\n", digi_opts_name(&o), (unsigned long)o.rate);
}

/* A SID write of the AY's at cycle at: at its time, LEAD_US behind */
static void sid_emit(void *ctx, uint32_t at, uint8_t reg, uint8_t val)
{
	(void)ctx;
	const uint32_t due = (uint32_t)start_us + (uint32_t)((int32_t)(at - frame_c0) * 2 / 3);   /* 1.5 MHz */
	sid_bus_queue(due, reg, val);
	viewer_sid(due, reg, val, C64_OUT_CLOCK_HZ);
}

static void sid_hush(void)
{
	sid_bus_flush();
	viewer_sid_reset();
}

/* The SID from now on, the AY's registers as they are */
static void sid_start(void)
{
	sound_pause();
	sid_hush();
	sid_bus_model(settings.sid_auto ? false : settings.sid8580);
	start_us = time_us_64() + LEAD_US - FRAME_US;   /* (the frame adds it) */
	frame_c0 = vx_cycle();
	struct vx_psg_write w[16];
	while (vx_psg_writes(w, 16) > 0) {}  /* (before now: in the registers) */
	ay2sid_init(&ay, C64_OUT_CLOCK_HZ, sid_emit, NULL, frame_c0);
	const uint8_t *r = vx_psg_regs();
	for (int i = 0; i < 14; i++) ay2sid_write(&ay, i, r[i], frame_c0);
	snd = SND_SID;
	hushed = false;
	printf("vectrex: sound on the SID\n");
}

static void sid_stop(void)
{
	if (snd != SND_SID) return;
	sid_hush();
	sound_resume();
	snd = SND_OFF;
}

static void sound_start(void)
{
	if (dac_digi) digi_start();
	else if (snd == SND_OFF) sid_start();
}

/* Core 1's job: the analog side as far as the 6809 has got (its own cycle counter on for the statistics).
 * It also sends the SID writes while the scene runs: their alarm's interrupt is core 1's (sid_irq) */
static volatile bool sid_irq_want, sid_irq_has;

static bool __not_in_flash_func(analog_job)(void)
{
	static bool dwt;
	if (!dwt) {
		*(volatile uint32_t *)0xE000EDFCu |= 1u << 24;
		*(volatile uint32_t *)0xE0001000u |= 1u;
		dwt = true;
	}
	if (sid_irq_has != sid_irq_want) {
		sid_bus_irq_here(sid_irq_want);
		sid_irq_has = sid_irq_want;
	}
	return vx_analog();
}

/* The SID's alarm to core 1 (with the job running) and back to core 0 */
static void sid_irq_to_core1(void)
{
	sid_bus_irq_here(false);            /* (an alarm meanwhile stays pending: core 1 takes it) */
	sid_irq_want = true;
	__sev();
}

static void sid_irq_back(void)
{
	sid_irq_want = false;
	__sev();
	while (sid_irq_has) tight_loop_contents();
	sid_bus_irq_here(true);
}

static void enter(bool attract)
{
	if (!vectrex_there()) {
		printf("vectrex: no ROMs in the flash (make vectrex)\n");
		return;
	}
	const int i = chosen % vectrex_cart_count();
	const struct store_file *f = i ? store_nth("vectrex/", i - 1) : NULL;
	const uint32_t size = f && f->size <= 0x10000 ? f->size : 0;

	memcpy(bios_ram, bios(), BIOS_SIZE);
	const uint8_t *cart = store_data(f);
	if (size && size <= CART_MAX) {
		memcpy(cart_ram, cart, size);
		cart = cart_ram;
	}
	struct vx_setup su = {bios_ram, cart, size, lines, LINES_MAX, AUDIO_HZ, true};
	vx_init(&su);
	vx_audio_synth(false);              /* (the samples only for a game that plays some) */
	snd = SND_OFF;
	dac_digi = false;
	beam_core1_job(analog_job);         /* the analog side on core 1 */
	sid_irq_to_core1();
	*(volatile uint32_t *)0xE000EDFCu |= 1u << 24;   /* DEMCR.TRCENA, DWT.CYCCNTENA: the 6809's share in the statistics */
	*(volatile uint32_t *)0xE0001000u |= 1u;
	entered = true;
	silent = attract;
	memset(&took, 0, sizeof took);
	memset(&last, 0, sizeof last);      /* (the Vectrex counts anew, too) */
	if (!silent) sound_start();
	printf("vectrex: %s (%lu bytes)\n", vectrex_cart_name_at(i), (unsigned long)size);
}

static void leave(void)
{
	if (!entered) return;
	sid_irq_back();
	beam_core1_job(NULL);               /* core 1 is out of the analog side: its code and variables may go */
	if (sound_on) digi_stop();          /* first: it reads the ring */
	sid_stop();
	snd = SND_OFF;
	entered = false;
}

static void update(bool paused, struct scope_input in, struct pad_state pad)
{
	if (!entered) return;
	if (paused) {                       /* the Vectrex waits behind the menu, the SID quiet */
		if (snd == SND_SID && !hushed) {
			sid_hush();
			hushed = true;
		}
		return;
	}
	if (snd == SND_SID && hushed) {     /* on again, as it was */
		hushed = false;
		sid_bus_model(settings.sid_auto ? false : settings.sid8580);   /* the menu may have changed it */
		start_us = time_us_64() + LEAD_US - FRAME_US;   /* (the frame adds it) */
		frame_c0 = vx_cycle();
		ay2sid_resend(&ay, frame_c0);
	}

	uint8_t b = 0;
	if (pad.buttons & PAD_SELECT) b |= 0x01;
	if (pad.buttons & PAD_VOLUME) b |= 0x02;
	if (pad.buttons & PAD_B) b |= 0x04;
	if ((pad.buttons & PAD_A) || (in.fire && !pad.up)) b |= 0x08;
	const bool left = pad.left || in.left, right = pad.right || in.right;
	const uint8_t x = left == right ? 128 : left ? 0 : 255;
	const uint8_t y = pad.up == pad.down ? 128 : pad.up ? 255 : 0;
	vx_input(b, x, y, 128, 128);
	if (silent && b) {                  /* a player: the sound comes on */
		silent = false;
		sound_start();
	}

	/* Never ahead of the clock: after a slow stretch the main loop catches up with frames in a row, and the
	   ring would overflow. The sound's lead and two frames more are enough: this frame waits */
	if (sound_on && !waiting && r_head - r_tail > LEAD + 2 * AUDIO_HZ / 50) {
		took.held++;
		return;
	}

	const uint64_t t0 = time_us_64();
	if (snd == SND_SID) {               /* this frame's SID writes: 20 ms after the last's, unless it fell behind */
		start_us += FRAME_US;
		if (start_us < t0 + LEAD_MIN || start_us > t0 + 2 * LEAD_US) start_us = t0 + LEAD_US;
		frame_c0 = vx_cycle();
	}
	vx_run(VX_FRAME);
	const uint32_t us = (uint32_t)(time_us_64() - t0);

	if (vx_dac_changes() > DAC_DIGI && !dac_digi) {   /* samples through the DAC: the SID can't play those */
		dac_digi = true;
		printf("vectrex: the game plays samples\n");
		if (snd == SND_SID) {
			sid_stop();
			digi_start();
		}
	}
	if (snd == SND_SID) {
		struct vx_psg_write w[16];
		int m;
		while ((m = vx_psg_writes(w, 16)) > 0)
			for (int k = 0; k < m; k++) ay2sid_write(&ay, w[k].reg, w[k].val, w[k].at);
		ay2sid_tick(&ay, vx_cycle());
	}

	float buf[256];
	int n;
	while ((n = vx_audio(buf, 256)) > 0)
		if (sound_on)
			for (int k = 0; k < n; k++) {
				if (r_head - r_tail >= RING) { full++; break; }
				ring[r_head++ & (RING - 1)] = (int16_t)(buf[k] * 32767.0f);
			}

	int nl;
	vx_frame_hold();
	vx_frame(&nl);
	took.dropped += (uint32_t)vx_frame_dropped();
	vx_frame_release();
	took.n++;
	took.sum += us;
	if (us > took.max) took.max = us;
	if (us > 17000) took.over++;
	took.lines += (uint32_t)nl;
	if ((uint32_t)nl > took.lines_max) took.lines_max = (uint32_t)nl;
}

/* The Vectrex's brightness (its intensity 0..127): as Vectrex_EMU measured the tube's cutoff, dark up to 27 */
static float level(unsigned z)
{
	if (z >= 63) return 0.55f + 0.45f * (float)z / 127.0f;
	if (z <= 27) return 0.0f;
	return powf(((float)z - 27.0f) / 36.5f, 1.7f);
}

/* A stroke p to q cut at +-m on the axis u (the other, v, follows): false if nothing is left */
static bool cut(float *pu, float *pv, float *qu, float *qv, float m)
{
	for (int side = -1; side <= 1; side += 2) {
		const float lim = (float)side * m;
		const bool p_out = side < 0 ? *pu < lim : *pu > lim, q_out = side < 0 ? *qu < lim : *qu > lim;
		if (p_out && q_out) return false;
		if (p_out || q_out) {
			const float t = (lim - *pu) / (*qu - *pu), v = *pv + (*qv - *pv) * t;
			if (p_out) { *pu = lim; *pv = v; } else { *qu = lim; *qv = v; }
		}
	}
	return true;
}

static void draw(struct scope_dl *dl)
{
	if (!entered) {
		scope_text(dl, "NO ROMS", 0.0f, 0.12f, 0.12f);
		scope_text(dl, "MAKE VECTREX", 0.0f, -0.12f, 0.09f);
		return;
	}
	/* The Vectrex's screen, 33 x 41: on the tube its corners touch the round edge, on a scope it fills the height */
	const bool tube = dl->round_r > 0.0f;
	const float k = tube ? SCOPE_TUBE_R / 26315.0f : 0.95f / (float)VX_HALF_H;
	const float mx = SCOPE_SIZE_FULL / (dl->gain_x > 0.0f ? dl->gain_x : 1.0f) - fabsf(dl->ox);
	const float my = SCOPE_SIZE_FULL / (dl->gain_y > 0.0f ? dl->gain_y : 1.0f) - fabsf(dl->oy);
	const float was = dl->bright;
	int n;
	vx_frame_hold();                    /* (core 1 waits with the next one meanwhile) */
	const struct vx_line *l = vx_frame(&n);

	for (int i = 0; i < n; i++) {
		const float lv = level(l[i].z);
		if (lv <= 0.0f) continue;
		dl->bright = BRIGHT * lv;
		float x0 = (float)l[i].x0 * k, y0 = (float)l[i].y0 * k, x1 = (float)l[i].x1 * k, y1 = (float)l[i].y1 * k;
		if (l[i].x0 == l[i].x1 && l[i].y0 == l[i].y1) {   /* a dot: the beam rested there */
			if (fabsf(x0) < mx && fabsf(y0) < my) scope_circle(dl, x0, y0, 0.004f, 0xFF);
			continue;
		}
		if (!cut(&x0, &y0, &x1, &y1, mx) || !cut(&y0, &x0, &y1, &x1, my)) continue;
		scope_line(dl, x0, y0, x1, y1);
	}
	vx_frame_release();
	dl->bright = was;
}

static const char *stats(void)
{
	static char s[160];
	struct vx_stats st;

	vx_get_stats(&st);
	const uint32_t cpu_us = (st.cpu_ticks - last.cpu_ticks) / 150u, alg_us = (st.alg_ticks - last.alg_ticks) / 150u, wait_us = (st.wait_ticks - last.wait_ticks) / 150u, frames = st.frames - last.frames;
	const uint64_t q = st.quiet - last.quiet, c = st.cycles - last.cycles;
	last = st;
	printf("vectrex: the 6809 %lu us a frame (%lu of them waiting for the analog side), the analog side %lu us, at rest %lu %% of the cycles\n",
	       (unsigned long)(frames ? cpu_us / frames : 0), (unsigned long)(frames ? wait_us / frames : 0), (unsigned long)(frames ? alg_us / frames : 0),
	       (unsigned long)(c ? q * 100 / c : 0));
	snprintf(s, sizeof s, "a frame takes %lu us, at most %lu, %lu of %lu over 17 ms; %lu lines a frame, at most %lu, %lu dropped; %lu bad opcodes",
	         (unsigned long)(took.n ? took.sum / took.n : 0), (unsigned long)took.max, (unsigned long)took.over, (unsigned long)took.n,
	         (unsigned long)(took.n ? took.lines / took.n : 0), (unsigned long)took.lines_max, (unsigned long)took.dropped,
	         st.bad_ops);
	if (snd == SND_SID) {
		struct sid_bus_stats sb;
		sid_bus_get_stats(&sb, true);
		static uint32_t ay_last;
		if (ay.writes < ay_last) ay_last = 0;   /* (started anew) */
		printf("vectrex: sound on the SID, %lu writes (%lu of them out), at most %lu us late, %lu dropped\n", (unsigned long)(ay.writes - ay_last),
		       (unsigned long)sb.writes, (unsigned long)sb.late_max, (unsigned long)sb.dropped);
		ay_last = ay.writes;
	}
	if (sound_on) {
		struct sid_bus_stats sb;
		sid_bus_get_stats(&sb, true);
		printf("vectrex: sound %lu gaps, %lu times full, %lu frames held back; SID %lu writes, at most %lu us late, %lu dropped\n", (unsigned long)gaps,
		       (unsigned long)full, (unsigned long)took.held, (unsigned long)sb.writes, (unsigned long)sb.late_max, (unsigned long)sb.dropped);
	}
	gaps = full = 0;
	memset(&took, 0, sizeof took);
	return s;
}

const struct mode vectrex_mode = {
	.parts = MODE_VECTREX,
	.there = vectrex_there,
	.enter = enter,
	.leave = leave,
	.update = update,
	.draw = draw,
	.stats = stats,
};
