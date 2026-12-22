/* A song as a WAV, 8 bits at 11025 Hz as the Pico sends it, but louder: song WAD D_E1M1 out.wav SECONDS.
   song WAD: all of them, once in parts of 315 samples, once of 32: must be the same */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lite_music.h"

static uint8_t wad[8 << 20];

static const uint8_t *find(const char *name, uint32_t i)        /* the lump, or the i-th with that beginning */
{
    uint32_t v[3], at, size;

    memcpy(v, wad + 8, 12);                             /* cutwad.py's: the lumps' number, buckets, where the list is */
    for (uint32_t k = 0; k < v[0]; k++) {
        const uint8_t *l = wad + v[2] + 28 * k;

        memcpy(&at, l + 12, 4);
        memcpy(&size, l + 16, 4);
        if (size && !strncmp((const char *)l, name, strlen(name)) && !i--) return wad + at;
    }
    return NULL;
}

static int all(void)
{
    enum { N = 300 * MUSIC_HZ / 10080 * 10080 };        /* longer than any */
    static float a[N], b[N];
    const uint8_t *s;
    uint32_t n = 0;
    float worst = 0;

    for (; (s = find("D_", n)); n++) {
        float peak = 0;

        memset(a, 0, sizeof a);
        memset(b, 0, sizeof b);
        music_start(s, 1);
        for (int i = 0; i < N; i += 315) if (!music_mix(a + i, 315)) return printf("songs: %u stops\n", n), 1;
        music_start(s, 1);
        for (int i = 0; i < N; i += 32) music_mix(b + i, 32);
        for (int i = 0; i < N; i++) { worst = fmaxf(worst, fabsf(a[i] - b[i])); peak = fmaxf(peak, fabsf(a[i])); }
        if (!(peak > .1f && peak < 1.5f)) return printf("songs: %u has a peak of %.2f\n", n, (double)peak), 1;
    }
    printf("songs: %u, in parts of any size the same (%g)\n", n, (double)worst);
    return n != 12 || worst > 1e-3f;
}

int main(int argc, char **argv)
{
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL, *o = f && argc > 4 ? fopen(argv[3], "wb") : NULL;

    if (!f || !fread(wad, 1, sizeof wad, f) || (argc > 2 && !o)) return fprintf(stderr, "usage: song WAD D_E1M1 out.wav SECONDS\n"), 1;
    if (argc < 3) return all();
    const uint8_t *song = find(argv[2], 0);
    if (!song) return fprintf(stderr, "no %s\n", argv[2]), 1;
    const uint32_t n = (uint32_t)atoi(argv[4]) * MUSIC_HZ;
    const uint32_t h[11] = { 0x46464952, 36 + n, 0x45564157, 0x20746d66, 16, 0x00010001, MUSIC_HZ, MUSIC_HZ, 0x00080001, 0x61746164, n };
    float sum = 0, peak = 0;

    fwrite(h, 1, sizeof h, o);
    music_start(song, 1);
    for (uint32_t i = 0; i < n; i++) {
        float x = 0;

        music_mix(&x, 1);
        peak = fmaxf(peak, fabsf(x));
        sum += x * x;
        fputc((int)fmaxf(0, fminf(255, roundf(x * 110) + 128)), o);
    }
    printf("%s: peak %.2f, rms %.3f\n", argv[2], (double)peak, (double)sqrtf(sum / (float)n));
    return fclose(o);
}
