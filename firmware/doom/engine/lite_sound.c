/*
 * Doom's sampled sounds, mixed to one stream of bytes for the SIDKick's DAC mode (the platform sends them:
 * src/main.c): instead of i_sound.c. No music. GPL-2.0-or-later, as Doom.
 */
#include <stdio.h>
#include <string.h>

#include "doomstat.h"
#include "i_sound.h"
#include "w_wad.h"

#include "lite.h"

int snd_samplerate = LITE_SOUND_HZ, snd_cachesize, snd_maxslicetime_ms, snd_musicdevice, snd_sfxdevice;
char *snd_musiccmd = "";

#define VOICES 8                                /* s_sound.c's channels */
static struct { const uint8_t *at, *end; int step, vol; } voice[VOICES];

/* The next n samples, unsigned; false: all is silent, and they are as well */
boolean lite_sound_mix(uint8_t *out, int n)
{
    boolean any = false;

    for (int i = 0; i < VOICES; i++) any |= voice[i].at != NULL;
    for (int k = 0; k < n; k++) {
        int s = 0;

        for (int i = 0; i < VOICES && any; i++) {
            if (!voice[i].at) continue;
            s += (*voice[i].at - 128) * voice[i].vol;
            voice[i].at += voice[i].step;
            if (voice[i].at >= voice[i].end) voice[i].at = NULL;
        }
        s = s / 127 + 128;
        out[k] = (uint8_t)(s < 0 ? 0 : s > 255 ? 255 : s);
    }
    return any;
}

int I_GetSfxLumpNum(sfxinfo_t *s)
{
    char name[12];

    if (s->link) s = s->link;
    snprintf(name, sizeof name, "ds%s", s->name);
    return W_GetNumForName(name);
}

int I_StartSound(sfxinfo_t *s, int channel, int vol, int sep)
{
    const uint8_t *p = W_CacheLumpNum(s->lumpnum, 0);
    const int size = W_LumpLength((unsigned)s->lumpnum);

    (void)sep;
    if (channel < 0 || channel >= VOICES || size < 48 || p[0] != 3) return channel;     /* (not in the Mac's cut WAD) */
    const int rate = p[2] | p[3] << 8, n = p[4] | p[5] << 8 | p[6] << 16;       /* 16 bytes at both ends are padding */
    if (n < 32 || n > size - 8) return channel;
    voice[channel].at = NULL;
    voice[channel].end = p + 8 + n - 16;
    voice[channel].step = rate > LITE_SOUND_HZ * 3 / 2 ? 2 : 1;
    voice[channel].vol = vol < 0 ? 0 : vol > 127 ? 127 : vol;
    voice[channel].at = p + 24;
    return channel;
}

void I_StopSound(int c) { if (c >= 0 && c < VOICES) voice[c].at = NULL; }
boolean I_SoundIsPlaying(int c) { return c >= 0 && c < VOICES && voice[c].at; }
void I_UpdateSoundParams(int c, int vol, int sep)
{
    (void)sep;
    if (c >= 0 && c < VOICES) voice[c].vol = vol < 0 ? 0 : vol > 127 ? 127 : vol;
}
void I_InitSound(boolean prefix) { (void)prefix; }
void I_ShutdownSound(void) {}
void I_UpdateSound(void) {}
void I_PrecacheSounds(sfxinfo_t *s, int n) { (void)s; (void)n; }
void I_BindSoundVariables(void) {}

void I_InitMusic(void) {}
void I_ShutdownMusic(void) {}
void I_SetMusicVolume(int v) { (void)v; }
void I_PauseSong(void) {}
void I_ResumeSong(void) {}
void *I_RegisterSong(void *d, int n) { (void)d; (void)n; return NULL; }
void I_UnRegisterSong(void *h) { (void)h; }
void I_PlaySong(void *h, boolean l) { (void)h; (void)l; }
void I_StopSong(void) {}
boolean I_MusicIsPlaying(void) { return false; }
