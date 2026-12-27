/*
 * An AdLib's sound chip (YM3812): nine voices of two operators, in float, at our own rate instead of the chip's
 * 49716 Hz, envelopes in steps of a few samples. By the chip's published workings, not by an emulator's code; test/
 * compares it with the engine's exact one (Nuked OPL3). It runs at twice the rate asked for, else its harsh sounds
 * fold back into it (up to 5 dB more). Left out: its drums, which the game doesn't use.
 * Float only. GPL-2.0, as Intenseflow.
 */
#include "adlib.h"

#include <math.h>
#include <string.h>

#define CHIP 49716.0f
#define STEP 8                                  /* samples between two looks at the envelopes */
#define QUIET 511.0f                            /* the envelope in steps of 0.1875 dB, 0 the loudest */

enum { ATTACK, DECAY, SUSTAIN, RELEASE };
typedef struct {
    uint8_t mult, tremolo, vibrato, hold, ksr, ksl, level, rate[4], sustain, wave, state;
    uint32_t phase, inc;
    float env, amp, old1, old2;
    float fade[4];                              /* a step's factor for the attack, steps of it for the others */
} op_t;
typedef struct { uint16_t fnum; uint8_t block, key, feedback, add; op_t op[2]; } voice_t;

static voice_t voice[9];
static float rate = CHIP, power[512 + 1], sine[1024];
static uint8_t deep;
static float amps[9][2], before[6];             /* the operators' loudness; the filter's last samples */
static float shake, wobble;                     /* tremolo's and vibrato's place, 0 to 1 */

static const float MULT[16] = { .5f, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 10, 12, 12, 15, 15 };
static const uint8_t KSL[16] = { 0, 32, 40, 45, 48, 51, 53, 55, 56, 58, 59, 60, 61, 62, 63, 64 };

/* What depends on a voice's pitch */
static void pitch(voice_t *v)
{
    const int code = v->block << 1 | (v->fnum >> 9 & 1);

    for (op_t &o : v->op) {
        o.inc = (uint32_t)((float)((uint32_t)v->fnum << v->block) * MULT[o.mult] * (4096.0f * CHIP / rate));
        for (int s = 0; s < 4; s++) {
            const int r = o.rate[s] ? o.rate[s] * 4 + (o.ksr ? code : code >> 2) : 0, hi = r > 63 ? 15 : r >> 2, lo = hi == 15 ? 0 : r & 3;   /* (no faster than 60) */
            /* steps of the envelope in STEP of our samples: 2^(hi - 13) (1 + lo / 4) in one of the chip's */
            const float n = r ? ldexpf(1.0f + (float)lo / 4.0f, hi - 13) * CHIP / rate * (float)STEP : 0.0f;

            o.fade[s] = s == ATTACK ? (hi == 15 ? 0.0f : expf(-0.1335f * n)) : n;       /* each takes an eighth off */
        }
    }
}

/* A write may come while adlib_mix() is interrupted by nothing, but interrupts it: single fields only */
void adlib_write(uint8_t reg, uint8_t val)
{
    static const int8_t slot[32] = { 0, 1, 2, 3, 4, 5, -1, -1, 6, 7, 8, 9, 10, 11, -1, -1, 12, 13, 14, 15, 16, 17, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };

    if (reg == 0xBD) { deep = val; return; }
    if (reg >= 0xA0 && reg < 0xD0) {
        if ((reg & 15) > 8) return;
        voice_t *v = &voice[reg & 15];

        switch (reg >> 4) {
        case 0xA: v->fnum = (uint16_t)((v->fnum & 0x300) | val); break;
        case 0xB: {
            const bool key = val & 0x20;

            v->fnum = (uint16_t)((v->fnum & 0xFF) | (val & 3) << 8);
            v->block = val >> 2 & 7;
            if (key && !v->key) for (op_t &o : v->op) { o.phase = 0; o.state = ATTACK; }
            if (!key && v->key) for (op_t &o : v->op) o.state = RELEASE;
            v->key = key;
            break;
        }
        default: v->feedback = val >> 1 & 7; v->add = val & 1; return;
        }
        pitch(v);
        return;
    }
    const int s = slot[reg & 31];
    if (s < 0) return;
    voice_t *v = &voice[s / 6 * 3 + s % 3];
    op_t *o = &v->op[s % 6 / 3];

    switch (reg >> 5) {
    case 1: o->tremolo = val >> 7; o->vibrato = val >> 6 & 1; o->hold = val >> 5 & 1; o->ksr = val >> 4 & 1; o->mult = val & 15; break;
    case 2: o->ksl = val >> 6; o->level = val & 63; break;
    case 3: o->rate[ATTACK] = val >> 4; o->rate[DECAY] = val & 15; break;
    case 4: o->sustain = val >> 4 == 15 ? 31 : val >> 4; o->rate[SUSTAIN] = o->rate[RELEASE] = val & 15; break;
    case 7: o->wave = val & 3; return;
    default: return;
    }
    pitch(v);
}

void adlib_reset(float hz)
{
    rate = 2.0f * hz;
    memset(voice, 0, sizeof voice);
    for (voice_t &v : voice) for (op_t &o : v.op) { o.env = QUIET; o.state = RELEASE; }
    for (int i = 0; i <= 512; i++) power[i] = i >= 511 ? 0.0f : powf(2.0f, -(float)i / 32.0f);
    for (int i = 0; i < 1024; i++) sine[i] = sinf(((float)i + 0.5f) * 6.2831853f / 1024.0f);
    deep = 0;
    memset(amps, 0, sizeof amps);
    memset(before, 0, sizeof before);
}

/* The next STEP samples' loudness at their end */
static float envelope(voice_t *v, op_t *o)
{
    switch (o->state) {
    case ATTACK:
        /* an eighth off, but the chip counts in whole steps, rounded up: without the 3.5 the end takes too long */
        o->env = (o->env + 4.5f) * o->fade[ATTACK] - 4.5f;
        if (!o->rate[ATTACK]) { o->env = QUIET; break; }
        if (o->env <= 0.5f) { o->env = 0.0f; o->state = DECAY; }
        break;
    case DECAY:
        o->env += o->fade[DECAY];
        if (o->env >= (float)(o->sustain << 4)) { o->env = (float)(o->sustain << 4); o->state = SUSTAIN; }
        break;
    case SUSTAIN:
        if (o->hold) break;                     /* (else it goes on falling) */
        [[fallthrough]];
    default: o->env += o->fade[o->state];
    }
    if (o->env > QUIET) o->env = QUIET;
    static const uint8_t shift[4] = { 8, 1, 2, 0 };
    const int k = (KSL[v->fnum >> 6] << 2) - ((8 - v->block) << 5);
    float a = o->env + (float)(o->level << 2) + (float)((k > 0 ? k : 0) >> shift[o->ksl]);
    if (o->tremolo) a += (deep & 0x80 ? 26.0f : 6.5f) * (shake < 0.5f ? 2.0f * shake : 2.0f - 2.0f * shake);
    return a >= QUIET ? 0.0f : power[(int)a];
}

static inline float wave(int w, uint32_t phase)
{
    const uint32_t i = phase >> 22;

    switch (w) {
    case 0: return sine[i];
    case 1: return i < 512 ? sine[i] : 0.0f;
    case 2: return sine[i & 511];
    default: return i & 256 ? 0.0f : sine[i & 255];
    }
}

static void voices(float *out, int n)
{
    for (int at = 0; at < n; at += STEP) {
        const int k = n - at < STEP ? n - at : STEP;

        shake += 3.7f * STEP / rate; if (shake >= 1.0f) shake -= 1.0f;
        wobble += 6.07f * STEP / rate; if (wobble >= 1.0f) wobble -= 1.0f;
        for (int i = 0; i < 9; i++) {
            voice_t *v = &voice[i];
            op_t *m = &v->op[0], *c = &v->op[1];

            if (!v->key && c->env >= QUIET && (!v->add || m->env >= QUIET) && amps[i][0] + amps[i][1] == 0.0f) continue;
            const float m2 = envelope(v, m), c2 = envelope(v, c), dm = (m2 - amps[i][0]) / STEP, dc = (c2 - amps[i][1]) / STEP;
            const float bend = (deep & 0x40 ? 0.0081f : 0.004f) * (wobble < 0.5f ? 4.0f * wobble - 1.0f : 3.0f - 4.0f * wobble);
            const uint32_t mi = m->inc + (m->vibrato ? (uint32_t)(int32_t)((float)m->inc * bend) : 0), ci = c->inc + (c->vibrato ? (uint32_t)(int32_t)((float)c->inc * bend) : 0);
            /* what an operator does to the other's phase: at its loudest four turns; the first to itself, 2^feedback / 64 of it twice */
            const float back = v->feedback ? ldexpf(4.0f, v->feedback - 9) * 1048576.0f : 0.0f;
            const int mw = m->wave, cw = c->wave;
            uint32_t mp = m->phase, cp = c->phase;
            float a = amps[i][0], b = amps[i][1], o1 = m->old1, o2 = m->old2;

            for (int j = 0; j < k; j++) {
                const float x = a * wave(mw, mp + (uint32_t)(int32_t)((o1 + o2) * back) * 4096u);

                o2 = o1; o1 = x;
                out[at + j] += v->add ? x + b * wave(cw, cp) : b * wave(cw, cp + (uint32_t)(int32_t)(x * 4194304.0f) * 4096u);
                mp += mi; cp += ci;
                a += dm; b += dc;
            }
            m->phase = mp; c->phase = cp;
            m->old1 = o1; m->old2 = o2;
            amps[i][0] = m2; amps[i][1] = c2;
        }
    }
}

#define PART 32
void adlib_mix(float *out, int n)
{
    static float at[6 + 2 * PART];

    for (int k; n > 0; n -= k, out += k) {
        k = n < PART ? n : PART;
        memcpy(at, before, sizeof before);
        memset(at + 6, 0, 2 * (size_t)k * sizeof at[0]);
        voices(at + 6, 2 * k);
        /* half the rate: a half-band low pass */
        for (int i = 0; i < k; i++) { const float *p = at + 2 * i; out[i] += 0.5f * p[3] + 0.28125f * (p[2] + p[4]) - 0.03125f * (p[0] + p[6]); }
        memcpy(before, at + 2 * k, sizeof before);
    }
}
