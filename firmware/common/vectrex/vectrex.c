/*
 * The Vectrex (vectrex.h): the 6522 VIA, the analog side, the AY-3-8912 and the bus, after Vectrex_EMU's
 * src/core/vecx.c and psg.c (github.com/hugonl31/Vectrex_EMU, GPL-3.0; it grew out of vecx), with its
 * default settings, the ones fitted to a real Vectrex, built in:
 *
 *  - the bus: a 6809 reads and writes the VIA in the instruction's last cycle. Each instruction runs once
 *    as a trial (RAM writes with an undo log); one that touched only RAM, the BIOS and the cartridge was the
 *    real run, one that touched the VIA runs again after the VIA and the analog side have run up to its last
 *    cycle. Reads where no chip answers give the data bus's last byte (open bus).
 *  - the 6522 as measured with test cartridges: timer 1 runs N+2 cycles and shows $FFFF for a cycle before
 *    it reloads in one-shot mode, reading a timer's low counter only clears its flag, the shift register
 *    shifts every other cycle in system-clock mode and raises its flag 2 cycles after the 8th bit.
 *  - the analog side: X gets the DAC 9 cycles late, Y its sample-and-hold 9 (the hold charging 70 % of the
 *    way a cycle), ZERO 8; the integrators start 5 and stop 7 cycles after RAMP; ZERO empties them as an RC
 *    (4.5 cycles X, 3.3 Y) while RAMP's input still flows; the zero reference charges 0.597 of the way a cycle
 *    and shifts the beam by 166 cycles of integration a DAC step; the beam follows the integrators through the
 *    deflection's lag (6 cycles); the beam stays lit half a cycle after /BLANK; the Y integrator's rail.
 *
 * Left out, as the clock's tube does them or nothing here needs them: the phosphor and the tube's look, the
 * mains hum (0 by default there too), the DAC's bit errors and the unit's rates (0 by default), the deflection
 * protect (off by default), the corners' curves in chords and the rests as pieces of their own (a line runs
 * from where the spot was when the integrators' speed changed to where it was at the next change: the same
 * ends, fewer strokes), speech modules, the 3D Imager, the light pen, flash and multi cartridges.
 */
#include "vectrex.h"

#include <math.h>
#include <string.h>

#include "e6809.h"

/* The controller puts what runs every cycle into RAM (from the flash it waited on the cache) */
#ifndef VX_RAM
#define VX_RAM
#endif
/* VX_WAKE: tells the other core (apart) there is work; VX_WAKE_SEV: the M33's SEV */
#if defined (VX_WAKE_SEV) && !defined (VX_WAKE)
#define VX_WAKE() __asm volatile ("sev")
#endif
#ifndef VX_WAKE
#define VX_WAKE() do {} while (0)
#endif

/* VX_TICKS_ADDR: a free-running cycle counter of the platform's, for the statistics (the 6809's share) */
#ifdef VX_TICKS_ADDR
#define VX_TICKS() (*(volatile uint32_t *) (VX_TICKS_ADDR))
static uint32_t cpu_ticks, alg_ticks, wait_ticks;
#define CPU_TIMED(x) do { uint32_t t_ = VX_TICKS (); x; cpu_ticks += VX_TICKS () - t_; } while (0)
#define ALG_TIMED(x) do { uint32_t t_ = VX_TICKS (); x; alg_ticks += VX_TICKS () - t_; } while (0)
#define WAIT_TIMED(x) do { uint32_t t_ = VX_TICKS (); x; wait_ticks += VX_TICKS () - t_; } while (0)
#else
#define CPU_TIMED(x) x
#define ALG_TIMED(x) x
#define WAIT_TIMED(x) x
#endif

const unsigned char *vx_bios;
unsigned char vx_ram[1024];
static const uint8_t *cart;
static uint32_t cart_size;
static uint64_t cyc;                    /* cycles since power-on */

/* ---- the AY-3-8912 (Vectrex_EMU's psg.c): stepped at clock / 8, box-filtered to the output rate, a DC
 * blocker (the amplifier's coupling) and a gentle low-pass (the small speaker) ---- */

#define PSG_TICK 187500                 /* chip steps per second */
#define AUDIO_RING 1024                 /* a power of two: 46 ms at 22 kHz, drained every frame */

static uint8_t psg_r[16];
static int psg_tcnt[3], psg_tout[3];
static int psg_ncnt, psg_npre, psg_lfsr = 1, psg_nout;
static int psg_ecnt, psg_estep = 15, psg_att, psg_alt, psg_hold, psg_holding, psg_evol;
static uint64_t psg_t;                  /* the cycle the chip has been stepped to */
static float psg_acc; static int psg_accn; static uint32_t psg_frac, audio_hz;
static float psg_hp_x, psg_hp_y, psg_lp, hp_k, lp_k;
static int psg_dac;                     /* the DAC on the sound line (signed), held when the mux moves on */
static int16_t audio[AUDIO_RING];
static uint32_t audio_head, audio_tail;
static bool psg_synth = true;           /* the samples: vx_audio_synth */
static uint32_t dac_changes;            /* the DAC on the sound line, for vx_dac_changes */
#define PSG_LOG 64                      /* a power of two: the AY's writes for vx_psg_writes */
static struct vx_psg_write psg_log[PSG_LOG];
static uint32_t psg_log_head, psg_log_tail;

/* the AY's levels (logarithmic), normalised */
static const float psg_vol[16] = { 0.0f, 0.0106f, 0.0150f, 0.0222f, 0.0320f, 0.0466f, 0.0665f, 0.1039f,
                                   0.1237f, 0.1986f, 0.2803f, 0.3548f, 0.4702f, 0.6008f, 0.7999f, 1.0f };

static void psg_env_restart (void)
{
	int s = psg_r[13] & 15;
	psg_att = (s & 4) ? 15 : 0;
	if (!(s & 8)) { psg_hold = 1; psg_alt = psg_att; } else { psg_hold = s & 1; psg_alt = s & 2; }
	psg_estep = 15; psg_holding = 0; psg_ecnt = 0;
	psg_evol = psg_estep ^ psg_att;
}

static void psg_env_step (void)
{
	if (psg_holding) return;
	psg_estep--;
	if (psg_estep < 0) {
		if (psg_hold) { if (psg_alt) psg_att ^= 15; psg_holding = 1; psg_estep = 0; }
		else { if (psg_alt) psg_att ^= 15; psg_estep &= 15; }
	}
	psg_evol = psg_estep ^ psg_att;
}

VX_RAM static void psg_emit (float v)
{
	float hp = v - psg_hp_x + hp_k * psg_hp_y;
	psg_hp_x = v; psg_hp_y = hp;
	psg_lp += (hp - psg_lp) * lp_k;
	float s = psg_lp * 1.0376f;          /* (Vectrex_EMU's 34000 of 32768) */
	if (s > 1.0f) s = 1.0f; else if (s < -1.0f) s = -1.0f;
	if (audio_head - audio_tail < AUDIO_RING) audio[audio_head++ & (AUDIO_RING - 1)] = (int16_t) (s * 32767.0f);
}

/* the chip's output at one tick: the channels on, the DAC beside them */
static float psg_level (const int *tout, int nout)
{
	const uint8_t *r = psg_r;
	float out = 0.0f;
	for (int c = 0; c < 3; c++) {
		int tone = tout[c] | ((r[7] >> c) & 1);
		int noise = nout | ((r[7] >> (c + 3)) & 1);
		if (tone & noise) out += psg_vol[r[8 + c] & 0x10 ? psg_evol : r[8 + c] & 15];
	}
	/* the DAC x 6 against the AY's three channels at 10 bits: the balance the MiSTer core measured on a
	 * real Vectrex's line out */
	return out / 3.0f + (float) psg_dac * (6.0f / 1023.0f);
}

/* A counter that counts to p and starts again (++t >= p: 0), q times: how often it did */
static inline uint32_t cnt_adv (int *t, int p, uint32_t q)
{
	if (!q) return 0;
	const uint32_t d = *t >= p ? 1u : (uint32_t) (p - *t);   /* the ticks to its first wrap */
	if (q < d) { *t += (int) q; return 0; }
	q -= d;
	*t = (int) (q % (uint32_t) p);
	return 1 + q / (uint32_t) p;
}

/* The chip up to now, a tick (clock / 8) at a time; the registers hold still meanwhile. Ticks that change
 * nothing heard and put out no sample go at once (their sum still tick by tick, as it was) */
VX_RAM static void psg_advance (void)
{
	if (!audio_hz || !psg_synth) { psg_t = cyc; return; }
	if (psg_t + 8 > cyc) return;
	uint32_t n = (uint32_t) ((cyc - psg_t) >> 3);
	psg_t += (uint64_t) n * 8;

	const uint8_t *r = psg_r;
	int p[3];
	for (int c = 0; c < 3; c++) { p[c] = r[c * 2] | ((r[c * 2 + 1] & 15) << 8); if (p[c] == 0) p[c] = 1; }
	int np = r[6] & 31; if (np == 0) np = 1;
	int ep = r[11] | (r[12] << 8); if (ep == 0) ep = 1;
	int t0 = psg_tcnt[0], t1 = psg_tcnt[1], t2 = psg_tcnt[2];
	int npre = psg_npre, ncnt = psg_ncnt, ecnt = psg_ecnt;
	float acc = psg_acc; int accn = psg_accn; uint32_t frac = psg_frac;
	/* the level changes only with what is heard: a tone on and not silent, the noise on, the envelope in use */
	unsigned mask = 0;
	for (int c = 0; c < 3; c++) {
		const int vol = r[8 + c] & 0x10 ? 16 : r[8 + c] & 15;
		if (!vol) continue;
		if (!((r[7] >> c) & 1)) mask |= 1u << c;
		if (!((r[7] >> (c + 3)) & 1)) mask |= 8u;
		if (vol == 16) mask |= 0xf0u;
	}
	unsigned key = ~0u;
	float out = 0.0f;

	while (n) {
		/* ticks from now in which nothing heard changes and no sample goes out */
		uint32_t q = n - 1;
		const uint32_t s1 = npre ? 1u : 2u;   /* the first tick at clock / 16 */
		if (mask & 1) { const uint32_t d = t0 >= p[0] ? 1u : (uint32_t) (p[0] - t0); if (q > d - 1) q = d - 1; }
		if (mask & 2) { const uint32_t d = t1 >= p[1] ? 1u : (uint32_t) (p[1] - t1); if (q > d - 1) q = d - 1; }
		if (mask & 4) { const uint32_t d = t2 >= p[2] ? 1u : (uint32_t) (p[2] - t2); if (q > d - 1) q = d - 1; }
		if (mask & 8) { const uint32_t j = ncnt >= np - 1 ? 1u : (uint32_t) (np - ncnt), d = s1 + 2 * (j - 1); if (q > d - 1) q = d - 1; }
		if ((mask & 0xf0) && !psg_holding) { const uint32_t j = ecnt >= ep - 1 ? 1u : (uint32_t) (ep - ecnt), d = s1 + 2 * (j - 1); if (q > d - 1) q = d - 1; }
		{ const uint32_t d = (PSG_TICK - frac + audio_hz - 1) / audio_hz; if (q > d - 1) q = d - 1; }
		if (q) {
			const unsigned k = ((unsigned) psg_tout[0] | (unsigned) psg_tout[1] << 1 | (unsigned) psg_tout[2] << 2 |
			                    (unsigned) psg_nout << 3 | (unsigned) psg_evol << 4) & mask;
			if (k != key) { key = k; out = psg_level (psg_tout, psg_nout); }
			psg_tout[0] ^= (int) (cnt_adv (&t0, p[0], q) & 1);
			psg_tout[1] ^= (int) (cnt_adv (&t1, p[1], q) & 1);
			psg_tout[2] ^= (int) (cnt_adv (&t2, p[2], q) & 1);
			const uint32_t z = q >= s1 ? 1 + (q - s1) / 2 : 0;   /* ticks at clock / 16 */
			npre ^= (int) (q & 1);
			for (uint32_t w = cnt_adv (&ncnt, np, z); w; w--) {
				psg_lfsr = (psg_lfsr >> 1) | (((psg_lfsr ^ (psg_lfsr >> 3)) & 1) << 16);
				psg_nout = psg_lfsr & 1;
			}
			for (uint32_t w = cnt_adv (&ecnt, ep, z); w; w--) psg_env_step ();
			for (uint32_t i = 0; i < q; i++) acc += out;
			accn += (int) q;
			frac += q * audio_hz;
			n -= q;
		}
		n--;
		if (++t0 >= p[0]) { t0 = 0; psg_tout[0] ^= 1; }
		if (++t1 >= p[1]) { t1 = 0; psg_tout[1] ^= 1; }
		if (++t2 >= p[2]) { t2 = 0; psg_tout[2] ^= 1; }
		npre ^= 1;
		if (!npre) {                    /* clock / 16 */
			if (++ncnt >= np) {
				ncnt = 0;
				psg_lfsr = (psg_lfsr >> 1) | (((psg_lfsr ^ (psg_lfsr >> 3)) & 1) << 16);
				psg_nout = psg_lfsr & 1;
			}
			if (++ecnt >= ep) { ecnt = 0; psg_env_step (); }
		}
		const unsigned k = ((unsigned) psg_tout[0] | (unsigned) psg_tout[1] << 1 | (unsigned) psg_tout[2] << 2 |
		                    (unsigned) psg_nout << 3 | (unsigned) psg_evol << 4) & mask;
		if (k != key) { key = k; out = psg_level (psg_tout, psg_nout); }
		acc += out; accn++;
		frac += audio_hz;
		if (frac >= PSG_TICK) {
			frac -= PSG_TICK;
			psg_emit (acc / (float) accn);
			acc = 0.0f; accn = 0;
		}
	}
	psg_tcnt[0] = t0; psg_tcnt[1] = t1; psg_tcnt[2] = t2;
	psg_npre = npre; psg_ncnt = ncnt; psg_ecnt = ecnt;
	psg_acc = acc; psg_accn = accn; psg_frac = frac;
}

static void psg_write (int reg, int val)
{
	psg_advance ();
	if (psg_log_head - psg_log_tail < PSG_LOG) {
		struct vx_psg_write *w = &psg_log[psg_log_head++ & (PSG_LOG - 1)];
		w->at = (uint32_t) cyc;
		w->reg = (uint8_t) (reg & 15);
		w->val = (uint8_t) val;
	}
	psg_r[reg & 15] = (uint8_t) val;
	if ((reg & 15) == 13) psg_env_restart ();
}

static void psg_dac_set (int v)
{
	if (v == psg_dac) return;
	psg_advance ();
	dac_changes++;
	psg_dac = v;
}

void vx_audio_synth (bool on)
{
	if (on && !psg_synth) psg_t = cyc;
	psg_synth = on;
}

int vx_psg_writes (struct vx_psg_write *buf, int max)
{
	int n = 0;
	while (psg_log_tail != psg_log_head && n < max) buf[n++] = psg_log[psg_log_tail++ & (PSG_LOG - 1)];
	return n;
}

uint32_t vx_dac_changes (void)
{
	const uint32_t n = dac_changes;
	dac_changes = 0;
	return n;
}

uint32_t vx_cycle (void) { return (uint32_t) cyc; }

const uint8_t *vx_psg_regs (void) { return psg_r; }

int vx_audio (float *buf, int max)
{
	psg_advance ();
	int n = 0;
	while (audio_tail != audio_head && n < max) buf[n++] = (float) audio[audio_tail++ & (AUDIO_RING - 1)] * (1.0f / 32768.0f);
	return n;
}

/* ---- the sound chip's registers as the VIA reaches them ---- */

static unsigned snd_regs[16];
static unsigned snd_select;

/* ---- the 6522 ---- */

static unsigned via_ora, via_orb, via_ddra, via_ddrb;
static unsigned via_t1on, via_t1int, via_t1c, via_t1ll, via_t1lh, via_t1pb7, t1_reloadnow;
static unsigned via_t2on, via_t2int, via_t2c, via_t2ll;
static unsigned via_sr, via_srb, via_src, via_srclk, via_srphase, sr_flagwait;
static unsigned via_acr, via_pcr, via_ifr, via_ier;
static unsigned via_ca2, via_cb2h, via_cb2s;

/* ---- the analog side. Positions in 1/ZS units, 0, 0 the screen's middle, y down (as vecx) ---- */

#define ZS 256
#define ALG_HALF_X 17500                /* (Vectrex_EMU's canvas, 35000 x 41000) */
#define ALG_HALF_Y 20500
#define ALG_CLIP 6000                   /* the beam is drawn this far past the canvas: the glass reaches there */
#define ALG_IN(x, y) ((x) >= -(ALG_HALF_X + ALG_CLIP) * (float) ZS && (x) < (ALG_HALF_X + ALG_CLIP) * (float) ZS && \
                      (y) >= -(ALG_HALF_Y + ALG_CLIP) * (float) ZS && (y) < (ALG_HALF_Y + ALG_CLIP) * (float) ZS)
#define DLY_X 9                         /* the S/H and ZERO delays (cycles) */
#define DLY_Y 9
#define DLY_Z 8
#define RAMP_ON 5                       /* the integrators start / stop so many cycles after RAMP */
#define RAMP_OFF 7
#define YSH_K 0.7f                      /* the Y hold closes this share of its gap to the DAC a cycle */
#define ZREF_K 0.597f                   /* the zero reference's */
#define ZERO_KX 0.19926f                /* ZERO's RC: 1 - exp (-1 / 4.5) */
#define ZERO_KY 0.26135f                /* 1 - exp (-1 / 3.3) */
#define OFS_K 166.0f                    /* cycles of integration a DAC step of the reference moves the beam */
#define LAG_K 0.15352f                  /* the deflection's lag: 1 - exp (-1 / 6) */
#define BEAM_OFF 0.5f                   /* the beam goes dark this much of a cycle after /BLANK */
#define Y_RAIL (30000 * ZS)             /* the Y integrator's swing ends here */

static unsigned alg_xsh, alg_zsh, alg_jsh, alg_compare;
static unsigned alg_jch[4];
static uint8_t dly_x[16], dly_y[16], dly_z[16];

/* what alg_step changes (alg_run_to keeps a copy of it in registers while it steps) */
struct alg {
	float yshf, rshf;                   /* the Y hold, the zero reference */
	unsigned ysh;                       /* (the Y hold, rounded) */
	int32_t curr_x, curr_y;             /* the integrators */
	float beam_x, beam_y;               /* the spot, behind them */
	unsigned dly_p;                     /* (the delays' write position) */
	uint32_t ramp_hist;                 /* bit k: RAMP was on k cycles ago */
	int vectoring;                      /* a line is being drawn: */
	float vec_x0, vec_y0, vec_x1, vec_y1, vec_cyc;
	int32_t vec_dx, vec_dy; unsigned vec_z, vec_flags;
	int quiet; unsigned idle_n;         /* at rest: see alg_step */
	uint32_t in_last, quiet_w;
	uint32_t held_w; unsigned held_ysh, held;   /* the inputs held for so many cycles (see alg_steady) */
};
static struct alg alg;
static uint64_t quiet_cycles;

/* The analog side never acts back on the 6809 or the VIA: it only takes what the VIA puts out. So the two run
 * apart: the VIA logs each change of those outputs, as a word, with its cycle, and the analog side works through
 * the log afterwards (alg_run_to), a stretch at a time, and skips a rest in one go. The same cycles, the same
 * results (the spans, alg_span: within rounding). The word: */
#define IN_XSH(w) ((w) & 0xffu)          /* the DAC, X's sample and hold */
#define IN_ZSH(w) (((w) >> 8) & 0xffu)   /* Z's hold: the brightness */
#define IN_MUX(w) (((w) >> 16) & 7u)     /* PB0-2: the mux, enabled when PB0 is low */
#define IN_CA2   (1u << 19)              /* /ZERO high: not zeroing */
#define IN_RAMP  (1u << 20)              /* /RAMP high: the integrators stopped */
#define IN_BLANK (1u << 21)              /* /BLANK high: the beam on */
#define IN_TEXT  (1u << 22)              /* (a hint, not compared) the BIOS's Print_Str runs */
#define IN_CUT   (1u << 23)              /* (in the log) a frame ends here */
#define EV_MAX 512                       /* a power of two */
static struct { uint32_t at, w; } ev[EV_MAX];
static unsigned ev_head, ev_tail;        /* (apart: the head the producer's, the tail the analog side's) */
static bool apart;
static uint32_t ev_pub;                  /* apart: the log is complete up to this cycle */
static uint32_t cuts;                    /* frames cut by the producer */
static int frame_lock;                   /* apart: the last frame held (vx_frame_hold) or being swapped */
static uint32_t w_last;                  /* the last word logged */
static uint32_t a_cyc, a_w;              /* the analog side: its next cycle, its inputs */
static int via_dirty;                    /* PB7 or the shift register's CB2 changed in this cycle */
static void ev_push (uint32_t at, int cut);

/* ---- the frames ---- */

static struct vx_line *lines;
static int lines_max, cur, n_cur, n_done, drop_cur, drop_done;
static uint32_t since_cut, frames;

static inline void frame_lock_take (void)
{
	while (__atomic_exchange_n (&frame_lock, 1, __ATOMIC_ACQUIRE)) {}
}
static inline void frame_lock_give (void) { __atomic_store_n (&frame_lock, 0, __ATOMIC_RELEASE); }

VX_RAM static void frame_cut (void)
{
	if (apart) {                        /* the caller may still draw the last one (vx_frame_hold): a while, then */
		unsigned i = 0;                 /* this frame is lost (the caller might wait for us meanwhile) */
		while (__atomic_exchange_n (&frame_lock, 1, __ATOMIC_ACQUIRE))
			if (++i == 1u << 18) { n_cur = 0; drop_cur = 0; frames++; return; }
	}
	n_done = n_cur; drop_done = drop_cur;
	cur ^= 1; n_cur = 0; drop_cur = 0;
	frames++;
	if (apart) frame_lock_give ();
}

void vx_frame_hold (void) { if (apart) frame_lock_take (); }
void vx_frame_release (void) { if (apart) frame_lock_give (); }

const struct vx_line *vx_frame (int *n)
{
	*n = n_done;
	return lines + (cur ^ 1) * lines_max;
}

int vx_frame_dropped (void) { return drop_done; }

static int16_t clamp16 (float v)
{
	return (int16_t) (v > 32767.0f ? 32767 : v < -32768.0f ? -32768 : (int) v);
}

VX_RAM static void add_line (float x0, float y0, float x1, float y1, unsigned z, float lit, unsigned flags)
{
	if (!(z & 0x7f) || !lines) return;
	if (n_cur >= lines_max) { drop_cur++; return; }
	struct vx_line *l = lines + cur * lines_max + n_cur++;
	l->x0 = clamp16 (x0 / ZS); l->y0 = clamp16 (-y0 / ZS);
	l->x1 = clamp16 (x1 / ZS); l->y1 = clamp16 (-y1 / ZS);
	l->z = (uint8_t) (z & 0x7f);
	l->flags = (uint8_t) flags;
	l->cycles = (uint16_t) (lit > 65535.0f ? 65535 : lit);
}

/* the sound chip's bus (BDIR, BC1 on PB4, PB3) */
VX_RAM static void snd_update (void)
{
	switch (via_orb & 0x18) {
	case 0x10:                          /* the sound chip takes data */
		if (snd_select != 14) {
			snd_regs[snd_select] = via_ora;
			psg_write ((int) snd_select, (int) via_ora);
		}
		break;
	case 0x18:                          /* it latches an address */
		if ((via_ora & 0xf0) == 0x00) snd_select = via_ora & 0x0f;
		break;
	}
}

/* the mux (PB1, PB2, enabled by PB0 low) and the joystick comparator, after a write to port A or B */
VX_RAM static void alg_update (void)
{
	alg_jsh = alg_jch[(via_orb >> 1) & 3];
	if ((via_orb & 0x01) == 0x00) {
		switch (via_orb & 0x06) {
		case 0x04:                      /* Z's hold: the brightness */
			alg_zsh = alg_xsh > 0x80 ? alg_xsh - 0x80 : 0;
			break;
		case 0x06:                      /* the sound line */
			psg_dac_set ((int) alg_xsh - 128);
			break;
		}                               /* (Y's hold and the zero reference charge in alg_step) */
	}
	alg_compare = alg_jsh > alg_xsh ? 0x20 : 0;
}

VX_RAM static void int_update (void)
{
	if ((via_ifr & 0x7f) & (via_ier & 0x7f)) via_ifr |= 0x80;
	else via_ifr &= 0x7f;
}

/* PB6 is the cartridge's A15 (a 3.3K pull-up: high while it is an input) */
static unsigned cart_bank (void)
{
	return (via_ddrb & 0x40) ? (via_orb >> 6) & 1 : 1;
}

/* the trial run (see vx_run): the RAM's writes are done (and can be undone), the others kept for later; a read
 * of the VIA, or too many writes, mark it */
int vx_trial, vx_ud_n;                   /* (e6809.c writes the RAM itself) */
int vx_touched, vx_wr_n;
unsigned vx_peek_room; int vx_peeked;  /* the VIA quiet for so many cycles: reads that don't change it are good */
unsigned short vx_ud_a[32]; unsigned char vx_ud_d[32];
static uint16_t wr_a[4]; static uint8_t wr_d[4];

VX_RAM unsigned char vx_bus_read (unsigned address)
{
	unsigned char data;

	if (vx_trial && (address & 0xf800) == 0xd000) {
		const unsigned r = address & 0xf;   /* (not the counters, SR, or port A with its handshake) */
		if (vx_peek_room && ((0xf8cdu >> r) & 1 || (r == 0x1 && (via_pcr & 0x0e) != 0x08))) vx_peeked = 1;
		else { vx_touched = 1; return 0; }
	}

	if ((address & 0xe000) == 0xe000) return vx_bios[address & 0x1fff];
	if ((address & 0xe000) == 0xc000) {
		if (address & 0x800) return vx_ram[address & 0x3ff];
		if (!(address & 0x1000)) return e6809_obus;      /* $C000-$C7FF: nothing answers */
		switch (address & 0xf) {
		case 0x0:                       /* the comparator is an input, PB6 the cartridge's line */
			if (via_acr & 0x80) data = (unsigned char) ((via_orb & 0x1f) | (cart_bank () << 6) | via_t1pb7 | alg_compare);
			else data = (unsigned char) ((via_orb & 0x9f) | (cart_bank () << 6) | alg_compare);
			return data;
		case 0x1:
			if ((via_pcr & 0x0e) == 0x08) { via_ca2 = 0; ev_push ((uint32_t) cyc, 0); }   /* CA2 in pulse or handshake mode: low on a read */
			/* fall through */
		case 0xf:
			if ((via_orb & 0x18) == 0x08) return (unsigned char) snd_regs[snd_select];   /* the sound chip drives port A */
			return (unsigned char) via_ora;
		case 0x2: return (unsigned char) via_ddrb;
		case 0x3: return (unsigned char) via_ddra;
		case 0x4:                       /* T1's low counter: clears the flag only, the timer runs on */
			data = (unsigned char) via_t1c;
			via_ifr &= 0xbf;
			int_update ();
			return data;
		case 0x5: return (unsigned char) (via_t1c >> 8);
		case 0x6: return (unsigned char) via_t1ll;
		case 0x7: return (unsigned char) via_t1lh;
		case 0x8:                       /* T2's low counter: the same */
			data = (unsigned char) via_t2c;
			via_ifr &= 0xdf;
			int_update ();
			return data;
		case 0x9: return (unsigned char) (via_t2c >> 8);
		case 0xa:
			data = (unsigned char) via_sr;
			via_ifr &= 0xfb;
			sr_flagwait = 0;
			via_srb = 0;
			via_srclk = 1;
			int_update ();
			return data;
		case 0xb: return (unsigned char) via_acr;
		case 0xc: return (unsigned char) via_pcr;
		case 0xd: return (unsigned char) via_ifr;
		default: return (unsigned char) (via_ier | 0x80);
		}
	}
	if (address < 0x8000) {
		if (!cart_size) return e6809_obus;                 /* an empty slot */
		uint32_t a = cart_size > 0x8000 ? (cart_bank () << 15 | address) : address;
		return a < cart_size ? cart[a] : 0;
	}
	return e6809_obus;                  /* $8000-$BFFF */
}

VX_RAM void vx_bus_write (unsigned address, unsigned char data)
{
	if (vx_trial) {
		if ((address & 0xf800) == 0xc800) {
			if (vx_ud_n < 32) {
				vx_ud_a[vx_ud_n] = (uint16_t) (address & 0x3ff); vx_ud_d[vx_ud_n++] = vx_ram[address & 0x3ff];
				vx_ram[address & 0x3ff] = data;
			} else vx_touched = 1;
		} else if ((address & 0xe000) != 0xc000) {
			/* the ROMs: nothing */
		} else if (vx_wr_n < 4) {
			wr_a[vx_wr_n] = (uint16_t) address; wr_d[vx_wr_n++] = data;
		} else vx_touched = 1;
		return;
	}
	if ((address & 0xe000) != 0xc000) return;              /* the ROMs */
	if (address & 0x800) vx_ram[address & 0x3ff] = data;   /* (RAM and the VIA may both be written) */
	if (!(address & 0x1000)) return;
	switch (address & 0xf) {
	case 0x0:
		via_orb = data;
		snd_update ();
		alg_update ();
		if ((via_pcr & 0xe0) == 0x80) via_cb2h = 0;      /* CB2 in pulse or handshake mode: low on a write */
		break;
	case 0x1:
		if ((via_pcr & 0x0e) == 0x08) via_ca2 = 0;
		/* fall through */
	case 0xf:
		via_ora = data;
		snd_update ();
		alg_xsh = data ^ 0x80;           /* port A is the DAC, the X sample and hold */
		alg_update ();
		break;
	case 0x2: via_ddrb = data; break;
	case 0x3: via_ddra = data; break;
	case 0x4: via_t1ll = data; break;
	case 0x5:                           /* T1 starts: it runs N+2 cycles (measured) */
		via_t1lh = data;
		via_t1c = ((via_t1lh << 8) | via_t1ll) + 1;
		via_ifr &= 0xbf;
		via_t1on = 1;
		via_t1int = 1;
		via_t1pb7 = 0;
		int_update ();
		break;
	case 0x6: via_t1ll = data; break;
	case 0x7: via_t1lh = data; break;
	case 0x8: via_t2ll = data; break;
	case 0x9:                           /* T2 starts: the BIOS's Wait_Recal, a new frame */
		via_t2c = (unsigned) (data << 8) | via_t2ll;
		via_ifr &= 0xdf;
		via_t2on = 1;
		via_t2int = 1;
		since_cut = 0;
		int_update ();
		ev_push ((uint32_t) cyc, 1);    /* (the analog side ends the frame when it gets there) */
		break;
	case 0xa:
		via_sr = data;
		via_srphase = 1;                /* system-clock mode: the first bit leaves at the next cycle */
		via_ifr &= 0xfb;
		sr_flagwait = 0;
		via_srb = 0;
		via_srclk = 1;
		int_update ();
		break;
	case 0xb: via_acr = data; break;
	case 0xc:
		via_pcr = data;
		via_ca2 = (via_pcr & 0x0e) == 0x0c ? 0 : 1;
		via_cb2h = (via_pcr & 0xe0) == 0xc0 ? 0 : 1;
		break;
	case 0xd:
		via_ifr &= ~(unsigned) (data & 0x7f);
		int_update ();
		break;
	case 0xe:
		if (data & 0x80) via_ier |= data & 0x7fu;
		else via_ier &= ~(unsigned) (data & 0x7f);
		int_update ();
		break;
	}
	if ((0x983fu >> (address & 15)) & 1) ev_push ((uint32_t) cyc, 0);   /* (what the analog side sees: ports, T1, ACR, PCR) */
}

/* ---- one cycle ---- */

VX_RAM static void via_sstep0 (void)
{
	if (sr_flagwait && !--sr_flagwait) { via_ifr |= 0x04; int_update (); }

	if (via_t1on && t1_reloadnow) {     /* one-shot: the latch back in, a cycle after $FFFF */
		t1_reloadnow = 0;
		via_t1c = (via_t1lh << 8) | via_t1ll;
	} else if (via_t1on) {
		unsigned was = via_t1c;
		via_t1c--;
		if (was == 0) {
			via_t1c &= 0xffff;
			if (via_acr & 0x40) {       /* free run */
				via_ifr |= 0x40;
				int_update ();
				via_t1pb7 = 0x80 - via_t1pb7;
				via_dirty = 1;
				via_t1c = (via_t1lh << 8) | via_t1ll;
			} else {
				t1_reloadnow = 1;
				if (via_t1int) {
					via_t1pb7 = 0x80;
					via_dirty = 1;
					via_t1int = 0;
					via_ifr |= 0x40;
					int_update ();
				}
			}
		}
	}

	if (via_t2on && (via_acr & 0x20) == 0x00) {
		via_t2c--;
		if ((via_t2c & 0xffff) == 0xffff && via_t2int) {
			via_ifr |= 0x20;
			int_update ();
			via_t2int = 0;
		}
	}

	unsigned t2shift = 0;
	via_src--;
	if ((via_src & 0xff) == 0xff) {
		via_src = via_t2ll;
		t2shift = via_srclk;
		via_srclk = !via_srclk;
	}

	if (via_srb < 8) {
		switch (via_acr & 0x1c) {
		case 0x04:                      /* in under T2 (0s: CB2 is an output) */
			if (t2shift) { via_sr <<= 1; via_srb++; }
			break;
		case 0x08:                      /* in under the system clock */
			via_sr <<= 1; via_srb++;
			break;
		case 0x10:                      /* out under T2, free running */
			if (t2shift) { via_cb2s = (via_sr >> 7) & 1; via_sr = (via_sr << 1) | via_cb2s; via_dirty = 1; }
			break;
		case 0x14:                      /* out under T2 */
			if (t2shift) { via_cb2s = (via_sr >> 7) & 1; via_sr = (via_sr << 1) | via_cb2s; via_srb++; via_dirty = 1; }
			break;
		case 0x18:                      /* out under the system clock: a bit every two cycles */
			if ((via_srphase ^= 1)) break;
			via_cb2s = (via_sr >> 7) & 1;
			via_sr = (via_sr << 1) | via_cb2s;
			via_srb++;
			via_dirty = 1;
			break;
		}
		if (via_srb == 8) {
			if ((via_acr & 0x1c) == 0x18) sr_flagwait = 2;   /* the flag 2 cycles after the 8th bit (measured) */
			else { via_ifr |= 0x04; int_update (); }
		}
	}
}

static inline void via_sstep1 (void)
{
	if ((via_pcr & 0x0e) == 0x0a) via_ca2 = 1;   /* the end of a CA2 / CB2 pulse */
	if ((via_pcr & 0xe0) == 0xa0) via_cb2h = 1;
}

/* One cycle of the analog side, its inputs w */
static inline __attribute__((always_inline)) void alg_step (struct alg *s, uint32_t w)
{
	const unsigned sig_blank = (w & IN_BLANK) ? 1 : 0, xsh = IN_XSH (w), zsh = IN_ZSH (w), mux = IN_MUX (w);

	const float yshf0 = s->yshf, rshf0 = s->rshf, bx0 = s->beam_x, by0 = s->beam_y;
	const int32_t cx0 = s->curr_x, cy0 = s->curr_y;

	/* the Y hold and the zero reference charge through the mux */
	if (mux == 0) {
		s->yshf += ((float) xsh - s->yshf) * YSH_K;
		s->ysh = (unsigned) (s->yshf + 0.5f);
	} else if (mux == 2)
		s->rshf += ((float) xsh - s->rshf) * ZREF_K;

	/* the delays */
	dly_x[s->dly_p & 15] = (uint8_t) xsh; dly_y[s->dly_p & 15] = (uint8_t) s->ysh; dly_z[s->dly_p & 15] = (w & IN_CA2) ? 1 : 0;
	s->dly_p++;
	const int32_t rsh = (int32_t) (s->rshf * ZS);
	const int32_t adx = (int32_t) dly_x[(s->dly_p - 1 - DLY_X) & 15] * ZS - rsh;
	const int32_t ady = rsh - (int32_t) dly_y[(s->dly_p - 1 - DLY_Y) & 15] * ZS;
	const unsigned zero_now = dly_z[(s->dly_p - 1 - DLY_Z) & 15];

	/* RAMP: the integrators run if it was on RAMP_ON to RAMP_OFF cycles ago */
	s->ramp_hist = s->ramp_hist << 1 | ((w & IN_RAMP) ? 0u : 1u);
	const int ramp = (s->ramp_hist >> RAMP_ON) & ((1u << (RAMP_OFF - RAMP_ON + 1)) - 1);

	int32_t sig_dx, sig_dy;
	if (zero_now == 0) {                /* ZERO: the integrators emptied as an RC, RAMP's input still flowing */
		sig_dx = (int32_t) ((float) -s->curr_x * ZERO_KX) + (ramp ? adx : 0);
		sig_dy = (int32_t) ((float) -s->curr_y * ZERO_KY) + (ramp ? ady : 0);
	} else if (ramp) {
		sig_dx = adx;
		sig_dy = ady;
	} else
		sig_dx = sig_dy = 0;

	if (!s->vectoring) {
		if (sig_blank && ALG_IN (s->beam_x, s->beam_y)) {
			s->vectoring = 1;
			s->vec_x0 = s->vec_x1 = s->beam_x; s->vec_y0 = s->vec_y1 = s->beam_y;
			s->vec_dx = sig_dx; s->vec_dy = sig_dy;
			s->vec_z = zsh; s->vec_cyc = 0.0f;
			s->vec_flags = (w & IN_TEXT) ? VX_LINE_TEXT : 0;
		}
	} else if (!sig_blank) {            /* /BLANK: the line ends, lit half a cycle on */
		s->vectoring = 0;
		float ex = 0.0f, ey = 0.0f;
		if (zero_now && ramp) { ex = BEAM_OFF * (float) sig_dx; ey = BEAM_OFF * (float) sig_dy; }
		add_line (s->vec_x0, s->vec_y0, s->vec_x1 + ex, s->vec_y1 + ey, s->vec_z, s->vec_cyc, s->vec_flags);
	} else if (sig_dx != s->vec_dx || sig_dy != s->vec_dy || zsh != s->vec_z) {
		add_line (s->vec_x0, s->vec_y0, s->vec_x1, s->vec_y1, s->vec_z, s->vec_cyc, s->vec_flags);   /* a new speed or brightness: a new line */
		if (ALG_IN (s->beam_x, s->beam_y)) {
			s->vec_x0 = s->vec_x1 = s->beam_x; s->vec_y0 = s->vec_y1 = s->beam_y;
			s->vec_dx = sig_dx; s->vec_dy = sig_dy;
			s->vec_z = zsh; s->vec_cyc = 0.0f;
		} else
			s->vectoring = 0;
	}

	s->curr_x += sig_dx;
	s->curr_y += sig_dy;
	if (s->curr_y > Y_RAIL) s->curr_y = Y_RAIL;
	else if (s->curr_y < -Y_RAIL) s->curr_y = -Y_RAIL;

	/* the spot: the integrators plus the reference's own shift, through the deflection's lag */
	const float sh = OFS_K * (s->rshf - 128.0f) * ZS;
	s->beam_x += ((float) s->curr_x - sh - s->beam_x) * LAG_K;
	s->beam_y += ((float) s->curr_y + sh - s->beam_y) * LAG_K;

	if (s->vectoring && ALG_IN (s->beam_x, s->beam_y)) {
		s->vec_x1 = s->beam_x; s->vec_y1 = s->beam_y;
		s->vec_cyc += 1.0f;
	}

	if ((w & ~IN_TEXT) == s->held_w && s->ysh == s->held_ysh) s->held++;
	else { s->held = 0; s->held_w = w & ~IN_TEXT; s->held_ysh = s->ysh; }

	/* at rest: nothing moved, nothing is drawn and the inputs held long enough for every delay to have them.
	 * Then a cycle changes nothing until the inputs do */
	const uint32_t in = (w & ~IN_TEXT) ^ s->ysh << 24 ^ (uint32_t) s->vectoring << 31;
	const int same = in == s->in_last;
	s->in_last = in;
	if (same && !s->vectoring && !sig_dx && !sig_dy && s->curr_x == cx0 && s->curr_y == cy0 &&
	    s->beam_x == bx0 && s->beam_y == by0 && s->yshf == yshf0 && s->rshf == rshf0) {
		if (++s->idle_n >= 32) { s->quiet = 1; s->quiet_w = w & ~IN_TEXT; }
	} else
		s->idle_n = 0;
}

/* (1 - LAG_K)^j and (1 - YSH_K)^j, for alg_steady */
#define POW_N 128
static float lag_pow[POW_N], ysh_pow[24];

/* RAMP as the integrators have it i cycles from now, if it is r_new (1: on) from now on */
static inline unsigned ramp_at (uint32_t hist, unsigned r_new, uint32_t i)
{
	const uint32_t h = (hist << (i + 1)) | (r_new ? (1u << (i + 1)) - 1 : 0u);   /* (i < 31) */
	return ((h >> RAMP_ON) & ((1u << (RAMP_OFF - RAMP_ON + 1)) - 1)) != 0;
}

/* Many cycles at once. In a stretch of the same inputs each delay's tap changes at most once, when the first new
 * value reaches it: between such changes the integrators run at a speed of their own and the spot follows them
 * through its lag, which has a closed form. alg_span_len says for how many cycles (at most max) nothing reaches
 * the integrators but the same; 1 while ZERO empties them (an RC on their own value) or the reference or the Y
 * hold still charge */
static inline __attribute__((always_inline)) uint32_t alg_span_len (const struct alg *s, uint32_t w, uint32_t max)
{
	const unsigned xsh = IN_XSH (w), mux = IN_MUX (w);
	if (mux == 2 && s->rshf != (float) xsh) return 1;
	if (mux == 0 && fabsf (s->yshf - (float) xsh) >= 0.4f) return 1;
	const unsigned p = s->dly_p, z_new = (w & IN_CA2) ? 1 : 0, r_new = (w & IN_RAMP) ? 0 : 1;
	const unsigned y_new = mux == 0 ? xsh : s->ysh;
	if (s->held >= 10 && (w & ~IN_TEXT) == s->held_w && y_new == s->held_ysh)
		return max;                     /* every delay has them */
	/* the taps' values at the cycle i from now: written before (the ring) or from now on (the new values) */
#define TAP_X(i) ((i) >= DLY_X ? xsh : dly_x[(p + (i) - DLY_X) & 15])
#define TAP_Y(i) ((i) >= DLY_Y ? y_new : dly_y[(p + (i) - DLY_Y) & 15])
#define TAP_Z(i) ((i) >= DLY_Z ? z_new : dly_z[(p + (i) - DLY_Z) & 15])
	const unsigned x0 = TAP_X (0), y0 = TAP_Y (0), z0 = TAP_Z (0), r0 = ramp_at (s->ramp_hist, r_new, 0);
	for (uint32_t i = 1; i < max && i < DLY_X + 1; i++)
		if (TAP_X (i) != x0 || TAP_Y (i) != y0 || TAP_Z (i) != z0 || ramp_at (s->ramp_hist, r_new, i) != r0) return i;
	return max;
#undef TAP_X
#undef TAP_Y
#undef TAP_Z
}

/* j such cycles under ZERO, dark: the integrators decay to RAMP's input over K, c = c* + (c0 - c*) q^j with
 * q = 1 - K (alg_step truncates every cycle, which leaves less than 1/50 of a unit behind), and the spot follows
 * them through its lag: beam = c* + off + A q^j + B (1 - L)^j, A = (c0 - c*) q L / (L - K) */
static inline void zero_axis (int32_t *curr, float *beam, int32_t in, float kz, float off, uint32_t j)
{
	const float q = 1.0f - kz, cs = (float) in / kz, d = (float) *curr - cs;
	float qj = 1.0f;                    /* q^j by squaring (j >= 256: nothing left) */
	if (j < 256) { float b = q; for (uint32_t e = j; e; e >>= 1, b *= b) if (e & 1) qj *= b; }
	else qj = 0.0f;
	const float rj = j < POW_N ? lag_pow[j] : 0.0f;
	const float a = d * q * LAG_K / (LAG_K - kz), b = *beam - (cs + off) - a;
	*curr = (int32_t) (cs + d * qj);
	*beam = cs + off + a * qj + b * rj;
}

/* j such cycles; false (nothing done) if a line would leave the canvas or the Y integrator reach its rail */
static inline __attribute__((always_inline)) bool alg_span (struct alg *s, uint32_t w, uint32_t j)
{
	const unsigned xsh = IN_XSH (w), zsh = IN_ZSH (w), mux = IN_MUX (w), blank = (w & IN_BLANK) ? 1 : 0;
	const unsigned p = s->dly_p, r_new = (w & IN_RAMP) ? 0 : 1;
	const unsigned y_new = mux == 0 ? xsh : s->ysh;

	/* the integrators' input over the span (as alg_step's first cycle of it) */
	const unsigned xt = dly_x[(p - DLY_X) & 15], yt = DLY_Y ? dly_y[(p - DLY_Y) & 15] : y_new;
	const uint32_t rh = s->ramp_hist << 1 | r_new;
	const int ramp = (rh >> RAMP_ON) & ((1u << (RAMP_OFF - RAMP_ON + 1)) - 1);
	const int32_t rsh = (int32_t) (s->rshf * ZS);
	const int32_t sig_dx = ramp ? (int32_t) xt * ZS - rsh : 0, sig_dy = ramp ? rsh - (int32_t) yt * ZS : 0;

	if (!dly_z[(p - DLY_Z) & 15]) {     /* ZERO: only dark (lit, the spot draws a curve: alg_step) */
		if (blank || s->vectoring) return false;
		const float sh0 = OFS_K * (s->rshf - 128.0f) * ZS;
		zero_axis (&s->curr_x, &s->beam_x, sig_dx, ZERO_KX, -sh0, j);
		zero_axis (&s->curr_y, &s->beam_y, sig_dy, ZERO_KY, sh0, j);
		goto rest;
	}

	const int64_t cy = (int64_t) s->curr_y + (int64_t) sig_dy * j;
	if (cy > Y_RAIL || cy < -Y_RAIL) return false;
	const int32_t cx = s->curr_x + sig_dx * (int32_t) j;
	const float sh = OFS_K * (s->rshf - 128.0f) * ZS, k = (1.0f - LAG_K) / LAG_K;
	const float f = j < POW_N ? lag_pow[j] : 0.0f;
	const float ex0 = (float) s->curr_x - sh - s->beam_x, ey0 = (float) s->curr_y + sh - s->beam_y;
	const float esx = (float) sig_dx * k, esy = (float) sig_dy * k;
	const float bx = (float) cx - sh - (esx + (ex0 - esx) * f);
	const float by = (float) cy + sh - (esy + (ey0 - esy) * f);

	/* the lines, as alg_step in the span's first cycle; a line has to stay on the canvas */
	const int in0 = ALG_IN (s->beam_x, s->beam_y);
	const int split = s->vectoring && blank && (sig_dx != s->vec_dx || sig_dy != s->vec_dy || zsh != s->vec_z);
	const int draws = blank && (s->vectoring ? (!split || in0) : in0);
	if (draws && !ALG_IN (bx, by)) return false;
	if (!s->vectoring) {
		if (draws) {
			s->vectoring = 1;
			s->vec_x0 = s->beam_x; s->vec_y0 = s->beam_y;
			s->vec_dx = sig_dx; s->vec_dy = sig_dy;
			s->vec_z = zsh; s->vec_cyc = 0.0f;
			s->vec_flags = (w & IN_TEXT) ? VX_LINE_TEXT : 0;
		}
	} else if (!blank) {
		s->vectoring = 0;
		const float ex = ramp ? BEAM_OFF * (float) sig_dx : 0.0f, ey = ramp ? BEAM_OFF * (float) sig_dy : 0.0f;
		add_line (s->vec_x0, s->vec_y0, s->vec_x1 + ex, s->vec_y1 + ey, s->vec_z, s->vec_cyc, s->vec_flags);
	} else if (split) {
		add_line (s->vec_x0, s->vec_y0, s->vec_x1, s->vec_y1, s->vec_z, s->vec_cyc, s->vec_flags);
		if (in0) {
			s->vec_x0 = s->beam_x; s->vec_y0 = s->beam_y;
			s->vec_dx = sig_dx; s->vec_dy = sig_dy;
			s->vec_z = zsh; s->vec_cyc = 0.0f;
		} else
			s->vectoring = 0;
	}
	if (s->vectoring) { s->vec_x1 = bx; s->vec_y1 = by; s->vec_cyc += (float) j; }
	else if (!sig_dx && !sig_dy) quiet_cycles += j;

	s->beam_x = bx; s->beam_y = by;
	s->curr_x = cx; s->curr_y = (int32_t) cy;
rest:
	if (mux == 0) { s->yshf = (float) xsh + (s->yshf - (float) xsh) * (j < 24 ? ysh_pow[j] : 0.0f); s->ysh = xsh; }
	const uint8_t z_new = (w & IN_CA2) ? 1 : 0;
	for (uint32_t i = 0; i < j && i < 16; i++) {
		dly_x[(p + i) & 15] = (uint8_t) xsh; dly_y[(p + i) & 15] = (uint8_t) y_new; dly_z[(p + i) & 15] = z_new;
	}
	s->dly_p = p + j;
	s->ramp_hist = j >= 32 ? (r_new ? 0xffffffffu : 0u) : (s->ramp_hist << j) | (r_new ? (1u << j) - 1 : 0u);
	if ((w & ~IN_TEXT) == s->held_w && s->ysh == s->held_ysh) s->held += j;
	else { s->held = j - 1; s->held_w = w & ~IN_TEXT; s->held_ysh = s->ysh; }
	s->in_last = (w & ~IN_TEXT) ^ s->ysh << 24 ^ (uint32_t) s->vectoring << 31;
	s->idle_n = 0;
	return true;
}

/* The analog side up to (not including) cycle `to`, through the log */
VX_RAM static void alg_run_to (uint32_t to)
{
	while ((int32_t) (to - a_cyc) > 0) {
		const unsigned head = __atomic_load_n (&ev_head, __ATOMIC_ACQUIRE);
		while (ev_tail != head && (int32_t) (ev[ev_tail & (EV_MAX - 1)].at - a_cyc) <= 0) {
			const uint32_t w = ev[ev_tail & (EV_MAX - 1)].w;
			__atomic_store_n (&ev_tail, ev_tail + 1, __ATOMIC_RELEASE);
			if (w & IN_CUT) frame_cut ();
			a_w = w & ~IN_CUT;
		}
		uint32_t until = to;
		if (ev_tail != head && (int32_t) (ev[ev_tail & (EV_MAX - 1)].at - to) < 0) until = ev[ev_tail & (EV_MAX - 1)].at;
		if (alg.quiet) {
			if ((a_w & ~IN_TEXT) == alg.quiet_w) {   /* at rest until the inputs change */
				quiet_cycles += until - a_cyc;
				__atomic_store_n (&a_cyc, until, __ATOMIC_RELEASE);
				continue;
			}
			alg.quiet = 0; alg.idle_n = 0;
		}
		struct alg l = alg;             /* (in registers) */
		const uint32_t w = a_w;
		uint32_t c = a_cyc;
		while (c != until && !l.quiet) {
			const uint32_t j = alg_span_len (&l, w, until - c);
			if (j > 1 && alg_span (&l, w, j)) c += j;
			else { alg_step (&l, w); c++; }
		}
		__atomic_store_n (&a_cyc, c, __ATOMIC_RELEASE);
		alg = l;
	}
}

/* The VIA's outputs now, for the analog side */
static inline uint32_t in_word (void)
{
	const unsigned ramp = (via_acr & 0x80) ? via_t1pb7 : (via_orb & 0x80);
	const unsigned blank = (via_acr & 0x10) ? via_cb2s : via_cb2h;
	return alg_xsh | alg_zsh << 8 | (via_orb & 7) << 16 | (via_ca2 ? IN_CA2 : 0) | (ramp ? IN_RAMP : 0) | (blank ? IN_BLANK : 0);
}

/* Log the outputs from cycle `at` on, if they changed (cut: a frame ends there in any case) */
VX_RAM static void ev_push (uint32_t at, int cut)
{
	const uint32_t w = in_word ();
	if (w == w_last && !cut) return;
	w_last = w;
	if (cut) cuts++;
	if (apart) {                        /* full: wait for the analog side (it has everything before at) */
		if (ev_head - __atomic_load_n (&ev_tail, __ATOMIC_ACQUIRE) >= EV_MAX) {
			__atomic_store_n (&ev_pub, at, __ATOMIC_RELEASE);
			VX_WAKE ();
			WAIT_TIMED (while (ev_head - __atomic_load_n (&ev_tail, __ATOMIC_ACQUIRE) >= EV_MAX) {});
		}
	} else {
		if (ev_head - ev_tail >= EV_MAX) ALG_TIMED (alg_run_to (at));   /* full: the analog side catches up */
		if (ev_head - ev_tail >= EV_MAX) {                  /* (all at this cycle: the newest wins) */
			const uint32_t o = ev[ev_tail++ & (EV_MAX - 1)].w;
			if (o & IN_CUT) frame_cut ();
		}
	}
	const unsigned pc = e6809_get_pc () & 0xffff;
	ev[ev_head & (EV_MAX - 1)].at = at;
	ev[ev_head & (EV_MAX - 1)].w = w | (pc >= 0xF495 && pc < 0xF511 ? IN_TEXT : 0) | (cut ? IN_CUT : 0);
	__atomic_store_n (&ev_head, ev_head + 1, __ATOMIC_RELEASE);
	if (apart) {                        /* everything before at is there: the analog side may go on */
		__atomic_store_n (&ev_pub, at, __ATOMIC_RELEASE);
		if (!(ev_head & 63)) VX_WAKE ();
	}
}

/* a CA2 / CB2 pulse is low: it ends after this cycle (via_sstep1) */
static inline int pulse_low (void)
{
	return ((via_pcr & 0x0e) == 0x0a && !via_ca2) || ((via_pcr & 0xe0) == 0xa0 && !via_cb2h);
}

/* How many cycles from now hold nothing for the VIA but counting: no timer runs out, no bit shifts, no flag is
 * due, no pulse ends (at most k) */
VX_RAM static unsigned via_quiet_for (unsigned k)
{
	if (sr_flagwait || pulse_low ()) return 0;
	if (via_srb < 8) {
		const unsigned m = via_acr & 0x1c;
		if (m == 0x04 || m == 0x08 || m == 0x10 || m == 0x14) return 0;   /* (0x18: via_skip_sr) */
	}
	if (via_t1on) {
		if (t1_reloadnow) return 0;
		if (k > (via_t1c & 0xffff)) k = via_t1c & 0xffff;
	}
	if (via_t2on && via_t2int && (via_acr & 0x20) == 0x00 && k > (via_t2c & 0xffff)) k = via_t2c & 0xffff;
	return k;
}

/* k such cycles at once */
VX_RAM static void via_skip (unsigned k)
{
	if (via_t1on) via_t1c -= k;
	if (via_t2on && (via_acr & 0x20) == 0x00) via_t2c -= k;
	const unsigned d = (via_src & 0xff) + 1;   /* the shift clock's divider: T2's low latch, as via_sstep0 */
	if (k < d) via_src -= k;
	else {                              /* it runs out, then every p cycles */
		const unsigned p = (via_t2ll & 0xff) + 1, m = (k - d) / p;
		via_src = via_t2ll - (k - d - m * p);
		via_srclk ^= (m + 1) & 1;
	}
	cyc += k;
	since_cut += k;
}

static inline void step (void)
{
	via_sstep0 ();
	if (via_dirty) { via_dirty = 0; ev_push ((uint32_t) cyc, 0); }
	cyc++;
	since_cut++;
	if (pulse_low ()) {                 /* the pulse ends after this cycle */
		via_sstep1 ();
		ev_push ((uint32_t) cyc, 0);
	}
}

/* ---- the analog side apart ---- */

VX_RAM bool vx_analog (void)
{
	const uint32_t to = __atomic_load_n (&ev_pub, __ATOMIC_ACQUIRE);
	if ((int32_t) (to - __atomic_load_n (&a_cyc, __ATOMIC_RELAXED)) <= 0) return false;
	ALG_TIMED (alg_run_to (to));
	return true;
}

bool vx_analog_behind (void)
{
	return (int32_t) (__atomic_load_n (&ev_pub, __ATOMIC_ACQUIRE) - __atomic_load_n (&a_cyc, __ATOMIC_ACQUIRE)) > 0;
}

/* ---- running ---- */

/* k such cycles while the shift register puts its bits out under the system clock, one every two cycles (as
 * via_sstep0); up to the 8th, then the flag's wait goes one cycle at a time. Returns the cycles done */
VX_RAM static unsigned via_skip_sr (unsigned k)
{
	const uint32_t at = (uint32_t) cyc;
	unsigned i = 0, ph = via_srphase;
	while (i < k) {
		ph ^= 1;
		i++;
		if (ph) continue;
		const unsigned was = via_cb2s;
		via_cb2s = (via_sr >> 7) & 1;
		via_sr = (via_sr << 1) | via_cb2s;
		if (via_cb2s != was) ev_push (at + i - 1, 0);
		if (++via_srb == 8) { sr_flagwait = 2; break; }
	}
	via_srphase = ph;
	via_skip (i);
	return i;
}

static void steps (unsigned n);

/* The shift register puts out its bits under the system clock (via_skip_sr) */
static inline bool sr_out (void) { return via_srb < 8 && (via_acr & 0x1c) == 0x18; }

/* How many cycles from now nothing happens to the VIA that the 6809 would see: no timer runs out, no flag
 * is set, no pulse ends (the shift register's bits may go out meanwhile: they only reach the analog side) */
VX_RAM static unsigned via_room (void)
{
	unsigned k = via_quiet_for (0xffffu);
	if (k && sr_out ()) {               /* its flag: 2 cycles after the 8th bit, which goes out in cycle t */
		const unsigned t = (via_srphase ? 1u : 2u) + 2u * (7u - via_srb);
		if (k > t + 1) k = t + 1;
	}
	return k;
}

/* The VIA n cycles on, inside its room */
static inline void via_catch (unsigned n)
{
	if (sr_out ()) steps (n);
	else via_skip (n);
}

/* n cycles: at once where they can be */
VX_RAM static void steps (unsigned n)
{
	while (n) {
		const unsigned k = via_quiet_for (n);
		if (!k) { step (); n--; }
		else if (via_srb < 8 && (via_acr & 0x1c) == 0x18) n -= via_skip_sr (k);
		else { via_skip (k); n -= k; }
	}
}

VX_RAM bool vx_run (uint32_t cycles)
{
	const uint32_t c0 = cuts;
	long left = (long) cycles;
	unsigned lag = 0, room = 0;         /* the VIA behind the 6809 by lag cycles, of room in which nothing happens to it */

	while (left > 0) {
		unsigned st[10], irq = via_ifr & 0x80, n, icycles, c, q;

		vx_trial = 1;                   /* the instructions that need nothing of the VIA, in a row */
		CPU_TIMED (q = e6809_run (irq, room > lag ? room - lag : 0, (unsigned) left, st, &n));
		vx_trial = 0;
		lag += q;
		left -= (long) q;
		if (n == ~0u) continue;
		if (!vx_touched && n && lag + n <= room) {
			if (!vx_wr_n) {                /* nothing for the VIA: it catches up later */
				lag += n;
				left -= (long) n;
				continue;
			}
			unsigned ports = 1;         /* only the ports and their directions: the VIA's time goes on as it was */
			for (c = 0; c < (unsigned) vx_wr_n; c++) if (!((0x800fu >> (wr_a[c] & 15)) & 1)) ports = 0;
			if (ports) {                /* (the writes in the instruction's last cycle) */
				if (lag + n > 1) via_catch (lag + n - 1);
				for (c = 0; c < (unsigned) vx_wr_n; c++) vx_bus_write (wr_a[c], wr_d[c]);
				via_catch (1);
				room -= lag + n;
				lag = 0;
				left -= (long) n;
				if (pulse_low ()) room = 0;
				continue;
			}
		}
		if (lag) { via_catch (lag); lag = 0; }
		if (!vx_touched && n) {            /* that was the real run; its writes to the VIA in its last cycle */
			if (vx_wr_n) {
				if (n > 1) steps (n - 1);
				for (c = 0; c < (unsigned) vx_wr_n; c++) vx_bus_write (wr_a[c], wr_d[c]);
				steps (1);
			} else
				steps (n);
			icycles = n;
		} else {                        /* the VIA: its access in the instruction's last cycle */
			while (vx_ud_n) { vx_ud_n--; vx_ram[vx_ud_a[vx_ud_n]] = vx_ud_d[vx_ud_n]; }
			e6809_restore (st);
			if (n > 1) steps (n - 1);
			CPU_TIMED (icycles = e6809_sstep (irq, 0));
			c = n ? n - 1 : 0;
			if (icycles > c) steps (icycles - c);
			if (icycles < n) icycles = n;
			if (!icycles) { step (); icycles = 1; }
		}
		left -= (long) icycles;
		if (since_cut > 2 * VX_FRAME) { since_cut = 0; ev_push ((uint32_t) cyc, 1); }   /* a game with timing of its own */
		room = via_room ();
	}
	if (lag) via_catch (lag);
	if (apart) {
		__atomic_store_n (&ev_pub, (uint32_t) cyc, __ATOMIC_RELEASE);
		VX_WAKE ();
	} else
		ALG_TIMED (alg_run_to ((uint32_t) cyc));
	return cuts != c0;
}

/* ---- setup ---- */

static void reset (bool warm)
{
	if (!warm) for (unsigned r = 0; r < 1024; r++) vx_ram[r] = (unsigned char) r;
	e6809_obus_idle = vx_bios[0x1fff];

	memset (psg_r, 0, sizeof psg_r);
	memset (psg_tcnt, 0, sizeof psg_tcnt); memset (psg_tout, 0, sizeof psg_tout);
	psg_ncnt = psg_npre = psg_nout = 0; psg_lfsr = 1;
	psg_env_restart ();
	psg_dac = 0; psg_t = cyc;
	memset (snd_regs, 0, sizeof snd_regs);
	snd_regs[14] = 0xff;                /* no button pressed */
	snd_select = 0;

	via_ora = via_orb = via_ddra = via_ddrb = 0;
	via_t1on = via_t1int = via_t1c = via_t1ll = via_t1lh = t1_reloadnow = 0;
	via_t1pb7 = 0x80;
	via_t2on = via_t2int = via_t2c = via_t2ll = 0;
	via_sr = 0; via_srb = 8; via_src = via_srclk = via_srphase = sr_flagwait = 0;
	via_acr = via_pcr = via_ifr = via_ier = 0;
	via_ca2 = 1; via_cb2h = 1; via_cb2s = 0;

	memset (&alg, 0, sizeof alg);
	alg_xsh = alg.ysh = 128; alg_zsh = 0; alg_jsh = 128; alg_compare = 0;
	for (int i = 0; i < 4; i++) alg_jch[i] = 128;
	alg.yshf = alg.rshf = 128.0f;
	memset (dly_x, 128, sizeof dly_x); memset (dly_y, 128, sizeof dly_y); memset (dly_z, 1, sizeof dly_z);
	alg.in_last = 0xffffffffu;
	alg.held_w = 0xffffffffu;
	if (lag_pow[0] != 1.0f) {
		lag_pow[0] = ysh_pow[0] = 1.0f;
		for (int i = 1; i < POW_N; i++) lag_pow[i] = lag_pow[i - 1] * (1.0f - LAG_K);
		for (int i = 1; i < 24; i++) ysh_pow[i] = ysh_pow[i - 1] * (1.0f - YSH_K);
	}
	ev_head = ev_tail = 0; via_dirty = 0;
	w_last = a_w = in_word ();
	a_cyc = ev_pub = (uint32_t) cyc;

	cur = 0; n_cur = n_done = drop_cur = drop_done = 0; since_cut = 0;

	e6809_reset ();
}

void vx_init (const struct vx_setup *s)
{
	vx_bios = s->bios;
	cart = s->cart_size ? s->cart : NULL;
	cart_size = cart ? s->cart_size : 0;
	lines = s->lines;
	lines_max = s->lines_max;
	apart = s->apart;
	cuts = 0; frame_lock = 0;
	audio_hz = s->audio_hz;
	if (audio_hz) {
		hp_k = expf (-6.2831853f * 20.0f / (float) audio_hz);              /* ~20 Hz: the coupling */
		lp_k = 1.0f - expf (-6.2831853f * 9000.0f / (float) audio_hz);    /* ~9 kHz: the speaker */
		if (lp_k > 1.0f) lp_k = 1.0f;
	}
	psg_hp_x = psg_hp_y = psg_lp = psg_acc = 0.0f; psg_accn = 0; psg_frac = 0;
	audio_head = audio_tail = 0;
	psg_synth = true; dac_changes = 0; psg_log_head = psg_log_tail = 0;
	cyc = 0; quiet_cycles = 0; frames = 0; e6809_bad = 0;
	reset (false);
}

void vx_reset_button (void) { reset (true); }

void vx_input (uint8_t buttons, uint8_t x1, uint8_t y1, uint8_t x2, uint8_t y2)
{
	snd_regs[14] = (uint8_t) ~buttons;  /* the AY's port A, low = pressed */
	alg_jch[0] = x1; alg_jch[1] = y1; alg_jch[2] = x2; alg_jch[3] = y2;
}

void vx_get_stats (struct vx_stats *st)
{
	st->cycles = cyc;
	st->quiet = quiet_cycles;
	st->bad_ops = e6809_bad;
	st->frames = frames;
#ifdef VX_TICKS_ADDR
	st->cpu_ticks = cpu_ticks;
	st->alg_ticks = alg_ticks;
	st->wait_ticks = wait_ticks;
#else
	st->wait_ticks = 0;
	st->cpu_ticks = 0;
	st->alg_ticks = 0;
#endif
}

unsigned vx_pc (void) { return e6809_get_pc () & 0xffff; }
