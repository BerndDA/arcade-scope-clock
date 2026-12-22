/*
 * Doom's songs in the manner of a SID: pulses with a moving width, sawtooth, triangle, noise by a shift register, one
 * resonant low pass for the guitars and basses, drums as a falling tone and noise. More voices than its three.
 * The song is Doom's own MUS lump, read in place, 140 ticks a second. Float only. GPL-2.0-or-later.
 */
#include <math.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <string.h>

#include "lite_music.h"

#define VOICES 12
#define TICK 140
#define DRUMS 15                        /* MUS's channel for them */

enum { PULSE, SAW, TRI, NOISE };
typedef struct {
    uint8_t wave; bool filter;
    float level, attack, decay, sustain, release;       /* times in seconds, decay and release to a third */
    float width, sweep;                                 /* the pulse's, and how far it moves */
    float vibrato;                                      /* in semitones, after a while */
} sound_t;

/* By General MIDI's families of eight, and the few that need their own */
static const sound_t family[16] = {
    { PULSE, false, .50f, .002f, .35f, .15f, .10f, .30f, .10f, 0 },      /* piano */
    { TRI,   false, .70f, .002f, .30f, .00f, .15f, .50f, .00f, 0 },      /* bells */
    { PULSE, false, .42f, .010f, .50f, .80f, .06f, .50f, .08f, .10f },   /* organ */
    { PULSE, true,  .60f, .003f, .40f, .45f, .05f, .35f, .15f, 0 },      /* guitar */
    { SAW,   true,  .95f, .003f, .35f, .55f, .05f, .50f, .00f, 0 },      /* bass */
    { SAW,   false, .46f, .060f, .50f, .80f, .15f, .50f, .00f, .15f },   /* strings */
    { SAW,   false, .42f, .080f, .50f, .85f, .20f, .50f, .00f, .12f },   /* ensemble */
    { SAW,   true,  .55f, .020f, .30f, .70f, .06f, .50f, .00f, .10f },   /* brass */
    { PULSE, false, .42f, .015f, .40f, .75f, .06f, .25f, .05f, .15f },   /* reed */
    { TRI,   false, .70f, .020f, .40f, .80f, .08f, .50f, .00f, .15f },   /* pipe */
    { PULSE, false, .45f, .003f, .40f, .70f, .06f, .25f, .15f, .15f },   /* lead */
    { SAW,   true,  .45f, .150f, .80f, .80f, .30f, .50f, .00f, .10f },   /* pad */
    { PULSE, true,  .45f, .100f, .80f, .70f, .30f, .20f, .20f, .10f },   /* effects */
    { PULSE, false, .50f, .002f, .25f, .10f, .08f, .20f, .05f, 0 },      /* plucked */
    { TRI,   false, .80f, .002f, .15f, .00f, .08f, .50f, .00f, 0 },      /* percussive */
    { NOISE, false, .40f, .050f, .50f, .50f, .20f, .50f, .00f, 0 },      /* noises */
};
static const sound_t timpani = { TRI, false, 1.1f, .002f, .25f, .00f, .20f, .50f, .00f, 0 };
static const sound_t plucked = { PULSE, false, .50f, .002f, .20f, .00f, .12f, .30f, .08f, 0 };      /* pizzicato, harp */
static const sound_t overdriven = { PULSE, true, .66f, .002f, .28f, .50f, .035f, .30f, .16f, .12f };
static const sound_t distorted  = { SAW,   true, .56f, .002f, .32f, .55f, .035f, .50f, .00f, .12f };

typedef struct { uint8_t lo, hi; float level, from, to, drop, tone, noise, rate, hiss; } drum_t;
static const drum_t drums[] = {         /* the tone's level, Hz, how fast it falls, its length; the noise's level, rate, length */
    { 35, 36, 1.25f, 210, 46, .028f, .130f, .25f, 5000, .008f },         /* kick */
    { 37, 40, .95f, 260, 150, .020f, .050f, .85f, 7000, .080f },         /* snare, clap */
    { 41, 41, .75f, 170, 75, .060f, .130f, .10f, 3000, .020f },          /* toms */
    { 42, 42, .00f, 0, 0, 1, .001f, .28f, 11025, .022f },                /* closed hat */
    { 43, 43, .75f, 190, 85, .060f, .130f, .10f, 3000, .020f },
    { 44, 44, .00f, 0, 0, 1, .001f, .24f, 11025, .028f },
    { 45, 45, .75f, 220, 100, .060f, .120f, .10f, 3000, .020f },
    { 46, 46, .00f, 0, 0, 1, .001f, .30f, 11025, .110f },                /* open hat */
    { 47, 48, .75f, 270, 130, .060f, .110f, .10f, 3000, .020f },
    { 49, 49, .00f, 0, 0, 1, .001f, .42f, 9500, .420f },                 /* crash */
    { 50, 50, .75f, 320, 160, .060f, .100f, .10f, 3000, .020f },
    { 51, 51, .10f, 2100, 2100, 1, .050f, .20f, 11025, .090f },          /* ride */
    { 52, 52, .00f, 0, 0, 1, .001f, .42f, 8000, .400f },
    { 53, 53, .22f, 1700, 1700, 1, .100f, .12f, 11025, .060f },          /* its bell */
    { 54, 58, .00f, 0, 0, 1, .001f, .38f, 10500, .360f },                /* other cymbals */
    { 59, 59, .10f, 2100, 2100, 1, .050f, .20f, 11025, .090f },
    { 75, 77, .40f, 2300, 2300, 1, .018f, .00f, 11025, .001f },          /* claves */
    { 80, 80, .20f, 4200, 4200, 1, .030f, .00f, 11025, .001f },          /* triangle */
    { 81, 81, .20f, 4200, 4200, 1, .200f, .00f, 11025, .001f },
    { 60, 127, .45f, 420, 330, .040f, .050f, .10f, 6000, .015f },        /* the rest */
};

typedef struct {
    const sound_t *s;                   /* NULL with a drum */
    const drum_t *d;
    uint8_t ch, note;
    bool held;
    float vol, env, amp, noise_amp, phase, inc, noise_phase, noise_now;
    float da, dn, width, rate;          /* for this tick: the levels' steps, the pulse, the noise */
    int age;
    uint32_t shift;
} voice_t;

static struct {
    const uint8_t *volatile song;
    const uint8_t *at;
    bool loop;
    int wait;                           /* ticks to the next event */
    float left;                         /* samples of this tick */
    struct { const sound_t *s; float gain; uint8_t velocity, bend; } ch[16];
    voice_t v[VOICES];
    float low, band, cutoff, f;            /* the filter */
    float block, block_in;              /* takes out what is constant */
} m;

static const sound_t *sound(int program)
{
    if (program == 47) return &timpani;
    if (program == 45 || program == 46) return &plucked;
    return program == 29 ? &overdriven : program == 30 || program == 31 ? &distorted : &family[program >> 3 & 15];
}

static float power(float x) { return x * sqrtf(x); }

static void rewind_song(const uint8_t *song)
{
    m.at = song + (song[6] | song[7] << 8);
    m.wait = 0;
    for (int i = 0; i < 16; i++) { m.ch[i].s = &family[0]; m.ch[i].gain = 1; m.ch[i].velocity = 100; m.ch[i].bend = 128; }
}

void music_start(const uint8_t *mus, int loop)
{
    m.song = NULL;                      /* music_mix, should it interrupt us, does nothing until the end */
    atomic_signal_fence(memory_order_seq_cst);
    memset(&m, 0, sizeof m);
    if (!mus || memcmp(mus, "MUS\x1a", 4)) return;
    m.loop = loop;
    rewind_song(mus);
    atomic_signal_fence(memory_order_seq_cst);
    m.song = mus;
}

static void note_on(int ch, int note)
{
    const drum_t *d = NULL;
    voice_t *v = NULL;

    if (ch == DRUMS) {
        for (unsigned i = 0; i < sizeof drums / sizeof *drums && !d; i++) if (note >= drums[i].lo && note <= drums[i].hi) d = &drums[i];
        if (!d) return;
    }
    for (int i = 0; i < VOICES && !v; i++) if (m.v[i].env > 0 && m.v[i].ch == ch && m.v[i].note == note) v = &m.v[i];   /* struck again */
    for (int i = 0; i < VOICES && !v; i++) if (m.v[i].env <= 0) v = &m.v[i];
    if (!v) {
        v = &m.v[0];
        for (int i = 1; i < VOICES; i++) if (m.v[i].env * m.v[i].vol < v->env * v->vol) v = &m.v[i];
    }
    v->s = d ? NULL : m.ch[ch].s;
    v->d = d;
    v->ch = (uint8_t)ch;
    v->note = (uint8_t)note;
    v->held = true;
    v->vol = power((float)m.ch[ch].velocity / 127);
    v->age = 0;
    if (!v->shift) v->shift = 0x7ffff8u >> (v - m.v);   /* each its own noise */
    if (v->env <= 0 || d) { v->phase = 0; v->amp = v->noise_amp = 0; }
    v->env = d ? 1 : 0.001f;
    if (!d && v->s->filter) m.cutoff = 1;
}

static void events(void)
{
    for (;;) {
        const uint8_t b = *m.at++, ch = b & 15;
        int a;

        switch (b >> 4 & 7) {
        case 0:
            a = *m.at++ & 127;
            for (int i = 0; i < VOICES; i++) if (m.v[i].ch == ch && m.v[i].note == a) m.v[i].held = false;
            break;
        case 1:
            a = *m.at++;
            if (a & 128) m.ch[ch].velocity = *m.at++ & 127;
            note_on(ch, a & 127);
            break;
        case 2: m.ch[ch].bend = *m.at++; break;
        case 3:
            a = *m.at++;
            if (a == 10 || a == 11) for (int i = 0; i < VOICES; i++) if (m.v[i].ch == ch) m.v[i].held = false;
            break;
        case 4:
            a = *m.at++;
            if (a == 0) m.ch[ch].s = sound(*m.at & 127);
            if (a == 3) m.ch[ch].gain = power((float)(*m.at & 127) / 100);
            m.at++;
            break;
        case 6:
            if (m.loop) { rewind_song(m.song); m.wait = 1; } else m.song = NULL;
            return;
        default: break;
        }
        if (b & 128) {
            m.wait = 0;
            do m.wait = m.wait << 7 | (*m.at & 127); while (*m.at++ & 128);
            if (m.wait) return;
        }
    }
}

static float shape(float t, float dt)       /* rounds a wave's edge (polyBLEP): else its overtones fold back at 11 kHz */
{
    if (t < dt) { t /= dt; return t + t - t * t - 1; }
    if (t > 1 - dt) { t = (t - 1) / dt; return t * t + t + t + 1; }
    return 0;
}

static float noise(voice_t *v, float rate)
{
    v->noise_phase += rate;
    if (v->noise_phase >= 1) {
        v->noise_phase -= 1;
        for (int i = 0; i < 5; i++) v->shift = v->shift << 1 | ((v->shift >> 22 ^ v->shift >> 17) & 1);
        v->noise_now = (float)(v->shift & 255) / 127.5f - 1;
    }
    return v->noise_now;
}

/* A voice's next tick, n samples */
static void tick(voice_t *v, int n)
{
    const float age = (float)v->age++ / TICK;
    float to, noise_to = 0, rate = 0, width = .5f;
    const float vol = v->vol * m.ch[v->ch].gain;

    if (v->d) {
        const drum_t *d = v->d;

        v->inc = (d->to + (d->from - d->to) * expf(-age / d->drop)) / MUSIC_HZ;
        to = vol * d->level * expf(-age / d->tone);
        noise_to = vol * d->noise * expf(-age / d->hiss);
        rate = d->rate / MUSIC_HZ;
        if (d->level * expf(-age / d->tone) + d->noise * expf(-age / d->hiss) < .004f) v->env = 0;
        if (!v->age || v->age == 1) { v->amp = to; v->noise_amp = noise_to; }     /* a hard start */
    } else {
        const sound_t *s = v->s;
        float semi = (float)v->note + ((float)m.ch[v->ch].bend - 128) / 64;

        if (!v->held) v->env *= expf(-1.f / TICK / s->release);
        else if (age < s->attack) v->env = (age + 1.f / TICK) / s->attack > 1 ? 1 : (age + 1.f / TICK) / s->attack;
        else v->env = s->sustain + (1 - s->sustain) * expf(-(age - s->attack) / s->decay);
        if (v->env < .01f) v->env = v->held && s->sustain > 0 ? v->env : 0;
        if (age > .25f) semi += s->vibrato * sinf(age * 35);
        if (v->ch & 1) semi += .06f;                                    /* two guitars in unison: wider */
        v->inc = 440 * exp2f((semi - 69) / 12) / MUSIC_HZ;
        while (v->inc > .24f) v->inc /= 2;
        width = s->width + s->sweep * sinf(age * 9);
        to = vol * s->level * v->env;
        rate = v->inc * 16 > 1 ? 1 : v->inc * 16;
    }
    v->da = (to - v->amp) / (float)n;
    v->dn = (noise_to - v->noise_amp) / (float)n;
    v->width = width;
    v->rate = rate;
}

static void play(voice_t *v, float *out, int n)
{
    const int wave = v->s ? v->s->wave : TRI;
    const float inc = v->inc, width = v->width, rate = v->rate;

    for (int i = 0; i < n; i++) {
        const float p = v->phase;
        float x;

        v->amp += v->da;
        if (wave == TRI) x = 4 * fabsf(p - .5f) - 1;
        else if (wave == SAW) x = 2 * p - 1 - shape(p, inc);
        else if (wave == NOISE) x = noise(v, rate);
        else {
            float q = p - width;
            if (q < 0) q += 1;
            x = (p < width ? 1.f : -1.f) + shape(p, inc) - shape(q, inc);
        }
        x *= v->amp;
        if (v->d) { v->noise_amp += v->dn; x += noise(v, rate) * v->noise_amp; }
        out[i] += x;
        v->phase = p + inc >= 1 ? p + inc - 1 : p + inc;
    }
}

int music_mix(float *out, int n)
{
    float dry[80], wet[80];

    if (!m.song) return 0;
    while (n > 0) {
        if (m.left < 1) {
            m.left += (float)MUSIC_HZ / TICK;
            if (m.wait <= 0) events();
            m.wait--;
            if (!m.song) return 0;                      /* its end */
            for (int i = 0; i < VOICES; i++) if (m.v[i].env > 0) tick(&m.v[i], (int)m.left);
            /* every struck note opens the filter, which then closes: 700 to 2400 Hz */
            m.cutoff *= .975f;
            m.f = 2 * sinf(3.14159f * (700 + 1700 * m.cutoff) / (2 * MUSIC_HZ));
        }
        const int k = (int)m.left < n ? (int)m.left : n;

        memset(dry, 0, sizeof dry);
        memset(wet, 0, sizeof wet);
        for (int i = 0; i < VOICES; i++) if (m.v[i].env > 0) play(&m.v[i], m.v[i].s && m.v[i].s->filter ? wet : dry, k);
        const float f = m.f, q = .75f;

        for (int i = 0; i < k; i++) {
            for (int j = 0; j < 2; j++) {               /* twice a sample, or it isn't stable */
                m.low += f * m.band;
                m.band += f * (wet[i] - m.low - q * m.band);
            }
            float x = m.low + .30f * m.band + .10f * wet[i] + dry[i];

            m.block += .003f * (x - m.block);
            x = (x - m.block) * .42f;
            out[i] += x / (1 + .35f * fabsf(x));        /* loud parts pressed, as by a SID's output */
        }
        out += k;
        n -= k;
        m.left -= (float)k;
    }
    return 1;
}
