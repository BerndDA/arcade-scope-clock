/*
 * sound DATA OUT.wav SECONDS song N | fx N | digi N [exact]: a song or an effect as the Pico plays it, or by the
 * engine's own exact chip (Nuked OPL3) at its rate. sound DATA compare: all of both, their loudness over time and
 * their spectrum compared. GPL-2.0, as Intenseflow.
 */
#include <math.h>
#include <stdio.h>
#include <vector>

#include "wl_def.h"
#undef abs
#undef exit
#undef free

extern "C" {
#include "opl3/opl3.h"
}
#include "adlib.h"
#include "data.h"
#include "lean_game.h"

static const uint8_t *d;
static const data_t *data;
enum { SONG, FX };

/* The notes of a song or an effect to a chip; samples: n of them after each of 700 steps a second */
template<class W, class S> static void play(int kind, int n, float seconds, W out, S samples)
{
    const part_t p = data->audio[kind == SONG ? STARTMUSIC + n : STARTADLIBSOUNDS + n];

    if (!p.at) return;
    if (kind == FX) {
        const AdLibSound *s = (const AdLibSound *)(const void *)(d + p.at);
        const Instrument *i = &s->inst;
        const uint8_t v[10] = { i->mChar, i->mScale, i->mAttack, i->mSus, i->mWave, i->cChar, i->cScale, i->cAttack, i->cSus, i->cWave };
        static const uint8_t r[5] = { alChar, alScale, alAttack, alSus, alWave };

        for (int k = 0; k < 10; k++) out((uint8_t)(r[k % 5] + (k < 5 ? 0 : 3)), v[k]);
        out(alFeedCon, 0);
        for (uint32_t k = 0; k < s->common.length; k++) {
            if (s->data[k]) { out(alFreqL, s->data[k]); out(alFreqH, (uint8_t)((s->block & 7) << 2 | 0x20)); } else out(alFreqH, 0);
            samples(5);
        }
        out(alFreqH, 0);
        samples(70);
        return;
    }
    const uint16_t *w = (const uint16_t *)(const void *)(d + p.at);
    int left = *w ? *w++ : (int)p.size;
    for (int t = 0; left >= 4 && t < (int)(seconds * 700.0f); w += 2, left -= 4) {
        out((uint8_t)w[0], (uint8_t)(w[0] >> 8));
        if (w[1]) samples(w[1]);
        t += w[1];
    }
}

static std::vector<float> ours(int kind, int n, float seconds, float hz)
{
    std::vector<float> v;
    float part = 0.0f;

    adlib_reset(hz);
    play(kind, n, seconds, adlib_write, [&](int steps) {
        part += (float)steps * hz / 700.0f;
        const size_t k = (size_t)part, at = v.size();
        part -= (float)k;
        v.resize(at + k);
        adlib_mix(v.data() + at, (int)k);
    });
    return v;
}
static std::vector<float> exact(int kind, int n, float seconds)
{
    static opl3_chip chip;
    std::vector<float> v;
    float part = 0.0f;

    OPL3_Reset(&chip, 49716);
    /* buffered, as the engine does: a little time after each write, else a note let go and struck again at once is not struck */
    OPL3_WriteReg(&chip, 1, 0x20);                              /* (an OPL3 knows the waves without it) */
    play(kind, n, seconds, [&](uint8_t r, uint8_t b) { OPL3_WriteRegBuffered(&chip, r, b); }, [&](int steps) {
        part += (float)steps * 49716.0f / 700.0f;
        for (; part >= 1.0f; part -= 1.0f) { int16_t s[2]; OPL3_GenerateResampled(&chip, s); v.push_back((float)s[0] / 4084.0f); }
    });
    return v;
}

static void wav(const char *name, const std::vector<float> &v, float hz, bool bytes)
{
    FILE *f = fopen(name, "wb");
    const uint32_t n = (uint32_t)v.size() * 2, rate = (uint32_t)hz;
    const auto u32 = [&](uint32_t x) { fwrite(&x, 4, 1, f); };

    fwrite("RIFF", 4, 1, f); u32(36 + n); fwrite("WAVEfmt ", 8, 1, f); u32(16); u32(1 | 1 << 16); u32(rate); u32(rate * 2); u32(2 | 16 << 16);
    fwrite("data", 4, 1, f); u32(n);
    for (float x : v) {
        float y = x * 26.0f;
        if (bytes) y = roundf(y);
        const int16_t s = (int16_t)fmaxf(-32767.0f, fminf(32767.0f, y * 256.0f));
        fwrite(&s, 2, 1, f);
    }
    fclose(f);
}

/* Loudness in windows of 1/20 s, one every 1/100 s, dB, in three bands (one-pole filters): how far ours is from the
   exact. (Side by side they won't do: of an effect of 17 Hz one edge, 5 ms late, falls into the next window: 11 dB) */
static std::vector<float> loud(const std::vector<float> &v, float hz, float lo, float hi)
{
    std::vector<float> r, part;
    const float a = 1.0f - expf(-6.2831853f * lo / hz), b = 1.0f - expf(-6.2831853f * hi / hz);
    float l = 0, h = 0, e = 0;
    size_t since = 0;

    for (size_t i = 0; i < v.size(); i++) {
        l += a * (v[i] - l); h += b * (v[i] - h);
        const float x = h - l;
        e += x * x;
        if ((double)(i + 1) >= (double)(part.size() + 1) * (double)hz / 100.0) { part.push_back(e / (float)(i + 1 - since)); e = 0; since = i + 1; }
    }
    for (size_t i = 4; i < part.size(); i++) r.push_back(10.0f * log10f((part[i - 4] + part[i - 3] + part[i - 2] + part[i - 1] + part[i]) / 5.0f + 1e-6f));
    return r;
}
static float apart(const std::vector<float> &a, const std::vector<float> &b, float *mean)
{
    float s = 0, m = 0;
    int n = 0;

    for (size_t i = 0; i < a.size() && i < b.size(); i++) if (a[i] > -45.0f || b[i] > -45.0f) { s += fabsf(a[i] - b[i]); m += a[i] - b[i]; n++; }
    *mean = n ? m / (float)n : 0.0f;
    return n ? s / (float)n : 0.0f;
}

int main(int argc, char **argv)
{
    static std::vector<uint8_t> file;
    FILE *f = argc > 2 ? fopen(argv[1], "rb") : NULL;

    if (!f) return 2;
    fseek(f, 0, SEEK_END); file.resize((size_t)ftell(f)); rewind(f);
    if (fread(file.data(), 1, file.size(), f) != file.size()) return 1;
    d = file.data(); data = (const data_t *)(const void *)d;
    const float hz = (float)LEAN_SOUND_HZ;
    if (!strcmp(argv[2], "compare")) {
        static const float band[3][2] = { { 60, 400 }, { 400, 1600 }, { 1600, 5000 } };
        float worst = 0;
        int silent = 0;

        for (int kind = SONG; kind <= FX; kind++) for (int n = 0; n < (kind == SONG ? NUMSNDCHUNKS - STARTMUSIC : NUMSOUNDS); n++) {
            const auto a = ours(kind, n, 30, hz), b = exact(kind, n, 30);
            if (a.empty()) continue;
            float peak = 0;
            for (float x : b) peak = fmaxf(peak, fabsf(x));
            if (peak < 0.02f) { if (kind == FX || data->audio[STARTMUSIC + n].size > 100) { printf("%s %d is silent\n", kind == SONG ? "song" : "fx", n); silent++; } continue; }
            printf("%s %2d %5.1f s:", kind == SONG ? "song" : "fx  ", n, (double)((float)a.size() / hz));
            for (const auto &k : band) {
                float mean;
                const float x = apart(loud(a, hz, k[0], k[1]), loud(b, 49716, k[0], k[1]), &mean);
                printf("  %+5.1f (%4.1f) dB", (double)mean, (double)x);
                if (x > worst) worst = x;
            }
            printf("\n");
        }
        printf("AdLib: at most %.1f dB apart in a band, %d silent\n", (double)worst, silent);
        return worst > 3.0f || silent;
    }
    if (argc < 6) return 2;
    const int kind = !strcmp(argv[4], "song") ? SONG : FX, n = atoi(argv[5]);
    const float s = (float)atof(argv[3]);
    const bool e = argc > 6;
    wav(argv[2], e ? exact(kind, n, s) : ours(kind, n, s, hz), e ? 49716.0f : hz, !e);
    return 0;
}
extern "C" void lean_free(void *) {}
extern "C" void lean_exit(int) { _Exit(1); }
void Quit(const char *, ...) { _Exit(1); }
const gamelayout_t *gamelayout;
