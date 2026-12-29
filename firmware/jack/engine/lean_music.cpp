/*
 * The game's song: the engine's own player (music.cpp, engine.txt) on Wolfenstein's AdLib chip (adlib.cpp), instead of the
 * engine's emulator. The player's steps come from lean_sound(), which may interrupt the rest: while a song is put there
 * or faded, it waits. GPL-2.0-or-later, as FITD; adlib.cpp GPL-2.0.
 */
#include "common.h"

#include <atomic>

#include "lean_music.h"
#include "../../wolfenstein/engine/adlib.h"

int callMusicDrv(int command, void *p);         /* music.cpp's: 0 a step, 2 the chip's start, 3 a song */
bool music_runs(void);
extern int musicVolume;

#define STEP (LEAN_SOUND_HZ * 750 / 44100)      /* samples between two steps, as the engine has it: 58.8 a second */

static volatile bool busy, there;
static inline void fence(void) { std::atomic_signal_fence(std::memory_order_seq_cst); }

void sendAdlib(int reg, int value) { adlib_write((uint8_t)reg, (uint8_t)value); }

int initMusicDriver(void)
{
    adlib_reset((float)LEAN_SOUND_HZ);
    callMusicDrv(2, NULL);
    return 0;
}

/* 0x8000 to that volume, a 127th each step; 0x40 stop; 0x80 start; 0x10 only asks */
static int fade(int volume, int which, int what)
{
    int p[3] = { volume, which, what };

    return callMusicDrv(5, p);
}
int fadeMusic(int volume, int which, int what)
{
    if (what == 0x10) return fade(volume, which, what);
    busy = true;
    fence();
    const int n = fade(volume, which, what);
    fence();
    busy = false;
    return n;
}

void playMusic(int n)
{
    if (currentMusic == n) return;
    currentMusic = (s16)n;
    char *song = n >= 0 ? HQR_Get(listMus, n) : NULL;

    if (n >= 0 && !song) return;
    busy = true;
    fence();
    fade(0, 0, 0x40);                      /* (none: also what was faded stops) */
    if (song) {
        callMusicDrv(3, song);
        callMusicDrv(2, NULL);
        fade(musicVolume, 0, 0x80);
        there = true;
    }
    fence();
    busy = false;
}

bool lean_music(float *out, int n)
{
    static int left = STEP;
    static int quiet;                           /* samples of silence after the song: then the chip rests */

    if (!there) return false;
    while (n > 0) {
        const int k = std::min(n, left);

        adlib_mix(out, k);
        for (int i = 0; i < k; i++) if (out[i] > 0.01f || out[i] < -0.01f) quiet = 0; else if (quiet < LEAN_SOUND_HZ) quiet++;
        out += k;
        n -= k;
        if ((left -= k) > 0) continue;
        left = STEP;
        if (!busy) callMusicDrv(0, NULL);       /* (else 17 ms later) */
    }
    if (!busy && !music_runs() && quiet >= LEAN_SOUND_HZ / 4) there = false;
    return true;
}
