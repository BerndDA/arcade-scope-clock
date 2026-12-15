/* MIDI on one SID, see midi_sid.h */
#include "midi_sid.h"

#include <math.h>
#include <string.h>

enum { TRI = 0x10, SAW = 0x20, PULSE = 0x40, NOISE = 0x80, GATE = 0x01 };
#define DRUM_CH 9
#define ARP_MAX 4
#define ARP_TICKS 4          /* 20 ms a note, a PAL frame as in C64 tunes */
#define LEAD_HOLD 100        /* the melody's voice stays its channel's for 0.5 s after its last note */
#define HR_TICKS (MS_DELAY - 1)

/* ------------------------------------------------------------- sounds */

struct patch {
	uint8_t wave, ad, sr;
	uint16_t pw;          /* pulse width, of 4096 */
	uint8_t pwm;          /* its sweep: width steps a tick */
	uint8_t vib;          /* vibrato after 0.3 s, cents */
};

/* By General MIDI group (program / 8), with some programs of their own below */
static const struct patch group_patch[16] = {
	{PULSE, 0x09, 0x58, 0x500, 8, 0},    /* piano */
	{TRI, 0x09, 0x09, 0, 0, 0},          /* bells, mallets */
	{PULSE, 0x00, 0xC3, 0x800, 4, 6},    /* organ */
	{PULSE, 0x09, 0x46, 0x300, 10, 0},   /* guitar */
	{PULSE, 0x08, 0x84, 0x700, 6, 0},    /* bass */
	{SAW, 0x54, 0xB8, 0, 0, 10},         /* strings */
	{SAW, 0x64, 0xA9, 0, 0, 8},          /* ensemble, voices */
	{SAW, 0x26, 0xA5, 0, 0, 8},          /* brass */
	{PULSE, 0x24, 0xB5, 0x380, 3, 12},   /* reed */
	{TRI, 0x34, 0xD5, 0, 0, 12},         /* pipe */
	{PULSE, 0x06, 0xB5, 0x600, 12, 12},  /* synth lead */
	{PULSE, 0x86, 0xA9, 0x600, 14, 6},   /* synth pad */
	{TRI, 0x48, 0x8A, 0, 0, 6},          /* effects */
	{PULSE, 0x08, 0x26, 0x280, 8, 0},    /* ethnic: plucked mostly */
	{TRI, 0x07, 0x07, 0, 0, 0},          /* percussive */
	{NOISE, 0x28, 0x08, 0, 0, 0},        /* sound effects */
};

static struct patch patch_of(uint8_t program)
{
	struct patch p = group_patch[program >> 3 & 15];
	switch (program) {
	case 6: case 7:   p.pw = 0x280; p.ad = 0x08; p.sr = 0x36; break;        /* harpsichord, clavinet */
	case 29: case 30: p.wave = SAW; p.ad = 0x08; p.sr = 0xA6; p.vib = 8; break;   /* overdriven guitars */
	case 32: case 35: p.wave = TRI; p.sr = 0xA4; break;                      /* acoustic, fretless bass */
	case 38: case 39: p.wave = SAW; break;                                   /* synth bass */
	case 45: case 46: p.ad = 0x08; p.sr = 0x18; p.vib = 0; break;            /* pizzicato, harp */
	case 47:          p.wave = TRI; p.ad = 0x08; p.sr = 0x08; p.vib = 0; break;   /* timpani */
	case 80:          p.pw = 0x800; p.pwm = 0; break;                        /* square */
	case 81:          p.wave = SAW; break;                                   /* sawtooth */
	default: break;
	}
	return p;
}

/* Drums: per tick a waveform and a pitch (a MIDI note). Envelope: from full, no sustain */
struct step { uint8_t wave, note, ticks; };
struct drum {
	uint8_t prio, ad, n;
	struct step s[7];
};
static const struct drum drums[] = {
	/* kick  */ {3, 0x08, 7, {{NOISE, 90, 1}, {TRI, 57, 1}, {TRI, 50, 2}, {TRI, 43, 2}, {TRI, 37, 3}, {TRI, 33, 4}, {TRI, 29, 4}}},
	/* snare */ {4, 0x08, 5, {{TRI, 62, 1}, {NOISE, 104, 2}, {TRI, 55, 1}, {NOISE, 100, 6}, {NOISE, 94, 10}}},
	/* tom   */ {2, 0x09, 4, {{NOISE, 80, 1}, {TRI, 4, 3}, {TRI, 1, 5}, {TRI, 0xFE, 12}}},   /* pitch from the note */
	/* hat   */ {1, 0x04, 1, {{NOISE, 106, 7}}},
	/* open  */ {1, 0x07, 1, {{NOISE, 106, 18}}},
	/* crash */ {2, 0x0A, 2, {{NOISE, 98, 4}, {NOISE, 105, 44}}},
};
enum { KICK, SNARE, TOM, HAT, OPEN, CRASH };

static int drum_of(uint8_t note)
{
	switch (note) {
	case 35: case 36:                                     return KICK;
	case 37: case 38: case 39: case 40:                   return SNARE;
	case 41: case 43: case 45: case 47: case 48: case 50: return TOM;
	case 60: case 61: case 62: case 63: case 64: case 65: case 66: return TOM;   /* bongos, congas, timbales */
	case 46:                                              return OPEN;
	case 49: case 52: case 55: case 57:                   return CRASH;
	default:                                              return HAT;
	}
}

/* ------------------------------------------------------------- what comes in */

struct note {
	uint8_t vel;         /* 0: off */
	bool pedal;          /* released, but the pedal holds it */
	uint32_t on;         /* when (count of notes): the newest wins */
};
static struct channel {
	struct note n[128];
	uint8_t active;      /* notes on */
	uint8_t program, volume, expression, mod;
	bool pedal;
	float bend;          /* semitones */
	float bend_range;
	uint8_t rpn_hi, rpn_lo;
	uint32_t last;       /* tick of its last note, or the last one it was the melody */
	float poly;          /* how many notes at once, lately */
} ch[16];
static uint32_t note_count, tick;
static int new_drum = -1;        /* this tick's, the most important */
static uint8_t new_drum_note, new_drum_vel;

static void channel_reset(struct channel *c)
{
	memset(c, 0, sizeof *c);
	c->volume = 100;
	c->expression = 127;
	c->bend_range = 2;
	c->rpn_hi = c->rpn_lo = 127;
	c->poly = 1;
}

static void note_off(struct channel *c, uint8_t n)
{
	if (!c->n[n].vel) return;
	if (c->pedal) {
		c->n[n].pedal = true;
		return;
	}
	c->n[n].vel = 0;
	c->active--;
}

static void release_pedal(struct channel *c)
{
	c->pedal = false;
	for (int n = 0; n < 128; n++)
		if (c->n[n].vel && c->n[n].pedal) note_off(c, (uint8_t)n);
}

static void control(struct channel *c, uint8_t cc, uint8_t v)
{
	switch (cc) {
	case 1:   c->mod = v; break;
	case 6:   if (!c->rpn_hi && !c->rpn_lo && v <= 24) c->bend_range = v; break;
	case 7:   c->volume = v; break;
	case 11:  c->expression = v; break;
	case 64:  if (v >= 64) c->pedal = true; else release_pedal(c); break;
	case 100: c->rpn_lo = v; break;
	case 101: c->rpn_hi = v; break;
	case 121: c->expression = 127; c->mod = 0; c->bend = 0; release_pedal(c); break;
	case 120: case 123: case 124: case 125: case 126: case 127:
		for (int n = 0; n < 128; n++) c->n[n].vel = 0;
		c->active = 0;
		break;
	default: break;
	}
}

void ms_midi(uint8_t status, uint8_t d1, uint8_t d2)
{
	int i = status & 15;
	struct channel *c = &ch[i];

	d1 &= 127;
	d2 &= 127;
	switch (status & 0xF0) {
	case 0x90:
		if (d2) {
			if (i == DRUM_CH) {
				int d = drum_of(d1);
				if (c->volume && (new_drum < 0 || drums[d].prio > drums[new_drum].prio)) {
					new_drum = d;
					new_drum_note = d1;
					new_drum_vel = d2;
				}
				break;
			}
			if (!c->n[d1].vel) c->active++;
			c->n[d1] = (struct note){.vel = d2, .on = ++note_count};
			c->last = tick;
			c->poly += (c->active - c->poly) * 0.15f;
			break;
		}
		/* fall through */
	case 0x80: if (i != DRUM_CH) note_off(c, d1); break;
	case 0xB0: control(c, d1, d2); break;
	case 0xC0: c->program = d1; break;
	case 0xE0: c->bend = (float)((d1 | d2 << 7) - 8192) / 8192.0f; break;
	default: break;
	}
}

/* ------------------------------------------------------------- the arrangement */

/* What a voice is to play from a tick on */
struct plan {
	bool start;                  /* a new note: the envelope starts */
	int8_t drum;                 /* -1: a note */
	uint8_t n;                   /* notes: 0 silent, more than 1: an arpeggio */
	uint8_t note[ARP_MAX];       /* a drum: [0] its MIDI note */
	uint8_t chan;
	uint8_t gain;                /* 0-15 */
};
static struct plan line[MS_DELAY + 1][3];   /* the delay: [tick % (MS_DELAY + 1)] is written now, the oldest played */

struct active { uint8_t chan, note, vel; uint32_t on; };

static int lead_ch = -1;
static float lead_was;           /* how much it looked like the melody */
static uint32_t prev_on[3];      /* the newest note of each voice, to see a new one */
static uint8_t prev_n[3];

static bool is_bass(const struct channel *c)
{
	return c->program >= 32 && c->program < 40;
}

static float loudness(const struct channel *c, uint8_t vel)
{
	return (float)vel * (float)c->volume * (float)c->expression * (1.0f / (127.0f * 127.0f * 127.0f));
}

/* How much a channel looks like the melody, given the highest note it plays */
static float lead_score(int i, const struct active *a)
{
	const struct channel *c = &ch[i];
	float s = (float)a->note + 40.0f * sqrtf(loudness(c, a->vel));

	s -= 9.0f * (c->poly > 3.0f ? 2.0f : c->poly - 1.0f);          /* chords aren't one */
	if (is_bass(c)) s -= 60;
	if (c->program >= 88 && c->program < 104) s -= 12;             /* pads, effects */
	if (c->program >= 48 && c->program < 52) s -= 8;               /* string ensembles */
	if (c->program >= 64 && c->program < 88) s += 8;               /* reeds, pipes, leads */
	if (i == lead_ch) s += 14;                                     /* no hopping about */
	return s;
}

static void set_note(struct plan *p, const struct active *a)
{
	*p = (struct plan){.drum = -1, .n = 1, .note = {a->note}, .chan = a->chan,
			   .gain = (uint8_t)(4.5f + 11.0f * sqrtf(loudness(&ch[a->chan], a->vel)))};
	if (p->gain > 15) p->gain = 15;
}

static void arrange(struct plan out[3])
{
	static struct active a[64];
	uint32_t on[3] = {0};
	int n = 0;

	for (int v = 0; v < 3; v++) out[v] = (struct plan){.drum = -1};
	for (int i = 0; i < 16; i++) {
		if (!ch[i].active || !ch[i].volume || !ch[i].expression) continue;
		for (int k = 0; k < 128 && n < 64; k++)
			if (ch[i].n[k].vel)
				a[n++] = (struct active){(uint8_t)i, (uint8_t)k, ch[i].n[k].vel, ch[i].n[k].on};
	}
#define TAKE(v, i) (on[v] = a[i].on, set_note(&out[v], &a[i]), a[i] = a[--n])

	/* The bass: a bass instrument's newest note, else the lowest one if it is low */
	int b = -1;
	for (int i = 0; i < n; i++)
		if (is_bass(&ch[a[i].chan]) && (b < 0 || a[i].on > a[b].on)) b = i;
	if (b < 0 && n > 1) {
		for (int i = 0; i < n; i++)
			if (a[i].note < 52 && (b < 0 || a[i].note < a[b].note)) b = i;
	}
	if (b >= 0) TAKE(2, b);

	/* The melody: its channel keeps the voice through short rests */
	if (lead_ch >= 0 && !ch[lead_ch].active && tick - ch[lead_ch].last > LEAD_HOLD) lead_ch = -1;
	int top[16], best = -1;
	float best_s = 0;
	for (int i = 0; i < 16; i++) top[i] = -1;
	for (int i = 0; i < n; i++)
		if (top[a[i].chan] < 0 || a[i].note > a[top[a[i].chan]].note) top[a[i].chan] = i;
	for (int i = 0; i < 16; i++) {
		if (top[i] < 0) continue;
		float s = lead_score(i, &a[top[i]]);
		if (best < 0 || s > best_s) {
			best = top[i];
			best_s = s;
		}
	}
	if (best >= 0 && lead_ch >= 0 && a[best].chan != lead_ch && !ch[lead_ch].active
	    && best_s < lead_was) best = -1;                /* a rest in the melody: no accompaniment in its place */
	if (best >= 0) {
		lead_ch = a[best].chan;
		lead_was = lead_score(lead_ch, &a[best]);   /* with the bonus of being it */
		ch[lead_ch].last = tick;
		TAKE(0, best);
	}

	/* The rest: without a bass the lowest takes its voice, the others the second one */
	if (out[2].n == 0 && n > 1) {
		int lo = 0;
		for (int i = 1; i < n; i++) if (a[i].note < a[lo].note) lo = i;
		TAKE(2, lo);
	}
	struct plan *p = &out[1];
	while (n > 0 && p->n < ARP_MAX) {
		/* The loudest first; a pitch already there adds nothing */
		int k = 0;
		float l = -1;
		for (int i = 0; i < n; i++) {
			float x = loudness(&ch[a[i].chan], a[i].vel);
			if (x > l) { l = x; k = i; }
		}
		struct active t = a[k];
		a[k] = a[--n];
		bool twice = (out[0].n && out[0].note[0] == t.note) || (out[2].n && out[2].note[0] == t.note);
		for (int i = 0; i < p->n; i++) twice |= p->note[i] == t.note;
		if (twice) continue;
		if (!p->n) set_note(p, &t);
		else p->note[p->n++] = t.note;
		if (t.on > on[1]) on[1] = t.on;
	}
#undef TAKE
	for (int i = 1; i < p->n; i++)          /* upwards */
		for (int j = i; j > 0 && p->note[j] < p->note[j - 1]; j--) {
			uint8_t t = p->note[j];
			p->note[j] = p->note[j - 1];
			p->note[j - 1] = t;
		}

	for (int v = 0; v < 3; v++) {
		/* Only a new note starts the envelope. When one ends and an older one is left, the pitch goes there */
		out[v].start = out[v].n && (on[v] > prev_on[v] || !prev_n[v]);
		prev_n[v] = out[v].n;
		if (on[v] > prev_on[v]) prev_on[v] = on[v];
	}
}

/* ------------------------------------------------------------- the voices */

static void (*sid)(uint8_t reg, uint8_t val);
static float note_freq[128];
static uint8_t shadow[25];
static bool known[25];

static struct voice {
	struct plan p;
	struct patch pt;
	uint32_t age;            /* ticks since the note's start */
	float width;             /* pulse width */
	int8_t width_dir;
	bool resting;            /* silenced for the next note */
	uint8_t wave;            /* the waveform stays on through the release */
	float freq;
	int8_t drum;             /* playing, -1 none */
	uint8_t drum_step, drum_left, drum_note;
	int now;                 /* for ms_voice_note() */
} vc[3];

static void reg(uint8_t r, uint8_t v)
{
	if (known[r] && shadow[r] == v) return;
	known[r] = true;
	shadow[r] = v;
	sid(r, v);
}

static void freq(int v, float f)
{
	uint32_t x = f > 65535.0f ? 65535 : (uint32_t)f;
	reg((uint8_t)(v * 7), (uint8_t)x);
	reg((uint8_t)(v * 7 + 1), (uint8_t)(x >> 8));
}

static float pitch(float semis)
{
	return exp2f(semis * (1.0f / 12.0f));
}

static void envelope(int v, uint8_t ad, uint8_t sr)
{
	reg((uint8_t)(v * 7 + 5), ad);
	reg((uint8_t)(v * 7 + 6), sr);
}

static void gate(int v, uint8_t wave, bool on)
{
	reg((uint8_t)(v * 7 + 4), (uint8_t)(wave | (on ? GATE : 0)));
}

static void drum_tick(int v)
{
	struct voice *s = &vc[v];
	const struct drum *d = &drums[s->drum];

	if (!s->drum_left) {
		if (++s->drum_step >= d->n) {    /* over: the bass goes on if it still sounds */
			s->drum = -1;
			gate(v, s->wave, false);
			if (s->p.n) {
				s->p.start = true;
				s->resting = true;
			}
			return;
		}
		s->drum_left = d->s[s->drum_step].ticks;
	}
	const struct step *t = &d->s[s->drum_step];
	int note = t->note;
	if (s->drum == TOM && t->wave == TRI) {
		int base = s->drum_note < 60 ? s->drum_note - 2 : s->drum_note - 8;   /* low to high as the kit's toms */
		note = base + (int8_t)t->note;
	}
	s->wave = t->wave;
	s->drum_left--;
	freq(v, note_freq[note & 127]);
	gate(v, t->wave, s->drum_step + 1 < d->n || s->drum_left > 0);
	s->now = -2;
}

static void start_note(int v)
{
	struct voice *s = &vc[v];
	uint8_t sus;

	s->pt = patch_of(ch[s->p.chan].program);
	if (v == 1 && s->p.n > 1 && (s->pt.sr >> 4) < 6) s->pt.sr = (uint8_t)(0x60 | (s->pt.sr & 15));   /* a chord has to be heard */
	sus = (uint8_t)((s->pt.sr >> 4) * s->p.gain / 15);
	envelope(v, s->pt.ad, (uint8_t)(sus << 4 | (s->pt.sr & 15)));
	s->age = 0;
	s->width = (float)s->pt.pw;
	s->width_dir = 1;
	s->resting = false;
	s->wave = s->pt.wave;
}

static void voice_tick(int v, const struct plan *now)
{
	struct voice *s = &vc[v];
	bool start = now->start;

	s->now = -1;
	if (now->drum >= 0) {
		s->drum = now->drum;
		s->drum_note = now->note[0];
		s->drum_step = 0;
		s->drum_left = drums[s->drum].s[0].ticks;
		gate(v, drums[s->drum].s[0].wave, false);
		envelope(v, drums[s->drum].ad, 0x04);
		s->resting = false;
	}
	s->p.start |= start;
	if (now->n) {
		start = s->p.start;
		s->p = *now;
		s->p.start = start;
	} else {
		s->p.n = 0;
		s->p.start = false;
	}
	if (s->drum >= 0) {
		drum_tick(v);
		if (s->drum >= 0) return;
	}

	if (s->p.n && s->p.start) {
		start_note(v);
		s->p.start = false;
	}
	/* A note starts soon: let the envelope settle at 0 */
	if (!s->resting) {
		for (int k = 1; k <= HR_TICKS; k++) {
			const struct plan *f = &line[(tick + 1 + (uint32_t)k) % (MS_DELAY + 1)][v];
			if (f->start || f->drum >= 0) {
				if (s->age < 4 && s->p.n) break;   /* not a note that has hardly begun */
				s->resting = true;
				envelope(v, 0, 0);
				gate(v, s->wave, false);
				break;
			}
		}
	}

	if (s->p.n) {
		const struct channel *c = &ch[s->p.chan];
		int note = s->p.note[s->age / ARP_TICKS % s->p.n];
		float cents = 0;
		float lfo = sinf((float)(s->age % 37) * (6.2831853f / 37.0f));   /* 5.4 Hz */
		while (note > 106) note -= 12;                   /* the SID ends there */
		if (s->p.n == 1 && s->age > 60) cents = (float)s->pt.vib;
		cents += (float)c->mod * 0.4f;
		s->freq = note_freq[note] * pitch(c->bend * c->bend_range + lfo * cents * 0.01f);
		if (s->pt.wave == PULSE) {
			s->width += (float)(s->width_dir * s->pt.pwm);
			if (s->width > 0xA00) s->width_dir = -1;
			if (s->width < 0x200) s->width_dir = 1;
			uint32_t w = (uint32_t)s->width;
			reg((uint8_t)(v * 7 + 2), (uint8_t)w);
			reg((uint8_t)(v * 7 + 3), (uint8_t)(w >> 8));
		}
		s->now = note;
		freq(v, s->freq);
		s->age++;
	}
	if (!s->resting) gate(v, s->wave, s->p.n > 0);
}

void ms_tick(void)
{
	struct plan *w = line[tick % (MS_DELAY + 1)];

	arrange(w);
	if (new_drum >= 0) {
		/* Hi-hats leave a bass note its start */
		if (drums[new_drum].prio > 1 || !w[2].start) {
			bool n = w[2].start;
			w[2].drum = (int8_t)new_drum;
			w[2].start = n;
			if (!w[2].n) w[2].note[0] = new_drum_note;
			else if (new_drum == TOM) w[2].drum = KICK;    /* its pitch would need the note's place */
		}
		new_drum = -1;
	}
	const struct plan *r = line[(tick + 1) % (MS_DELAY + 1)];
	for (int v = 0; v < 3; v++) voice_tick(v, &r[v]);
	tick++;
}

void ms_init(void (*write)(uint8_t, uint8_t), uint32_t clock_hz)
{
	sid = write;
	for (int n = 0; n < 128; n++)
		note_freq[n] = 440.0f * pitch((float)(n - 69)) * 16777216.0f / (float)clock_hz;
	ms_stop();
	ms_resume();
}

void ms_resume(void)
{
	memset(known, 0, sizeof known);
	for (uint8_t r = 0; r < 24; r++) reg(r, 0);
	reg(24, 15);
}

void ms_stop(void)
{
	for (int i = 0; i < 16; i++) channel_reset(&ch[i]);
	for (int i = 0; i <= MS_DELAY; i++)
		for (int v = 0; v < 3; v++) line[i][v] = (struct plan){.drum = -1};
	for (int v = 0; v < 3; v++) {
		uint8_t wave = vc[v].wave;
		vc[v] = (struct voice){.drum = -1, .now = -1, .wave = wave, .p = {.drum = -1}};
		prev_on[v] = 0;
		prev_n[v] = 0;
		gate(v, wave, false);
	}
	lead_ch = -1;
	new_drum = -1;
	note_count = 0;
}

bool ms_idle(void)
{
	for (int i = 0; i < 16; i++) if (ch[i].active) return false;
	for (int v = 0; v < 3; v++) {
		if (vc[v].p.n || vc[v].drum >= 0) return false;
		for (int i = 0; i <= MS_DELAY; i++) if (line[i][v].n || line[i][v].drum >= 0) return false;
	}
	return true;
}

int ms_voice_note(int v)
{
	return vc[v].now;
}
