/*
 * The engine's sound (id_sd.cpp) for one stream of bytes, the SIDKick's DAC mode: its sampled sounds, eight at a time,
 * read in place, and AdLib's effects and songs by adlib.cpp, the notes 700 steps a second as in the original.
 * lean_sound() may interrupt the rest (on the Pico it does): what it reads is switched off first and on last.
 * No stereo: the clock has one speaker. GPL-2.0, as Intenseflow.
 */
#include <atomic>

#include "wl_def.h"
#undef abs

#include "adlib.h"
#include "data.h"
#include "lean_game.h"

const data_t *lean_data(void);

globalsoundpos channelSoundPos[NUM_DIGI_CHANNELS];
boolean AdLibPresent = true, SoundBlasterPresent = true, SBProPresent, SoundPositioned;
SDMode SoundMode;
SMMode MusicMode;
SDSMode DigiMode;
int DigiMap[LASTSOUND], DigiChannel[STARTMUSIC - STARTDIGISOUNDS];

#define RESERVED 2                              /* the player's weapon, a boss's */
static struct { const uint8_t *at, *end; int half, vol; uint32_t started; } digi[NUM_DIGI_CHANNELS];
static uint32_t plays;

static const uint8_t *volatile fx;              /* AdLib's effect */
static uint32_t fx_left;
static uint8_t fx_block;
static volatile soundnames playing;
static volatile word priority;
static int left, right;

static struct { volatile bool on; const word *start, *at; int size, left; uint32_t time, next; } song;

static inline void fence(void) { std::atomic_signal_fence(std::memory_order_seq_cst); }

/* 700 times a second: the song's next notes; 140: the effect's */
static void tick(void)
{
    static int fifth;

    if (++fifth == 5) {
        fifth = 0;
        const uint8_t *p = fx;
        if (p) {
            if (*p) { adlib_write(alFreqL, *p); adlib_write(alFreqH, fx_block); } else adlib_write(alFreqH, 0);
            fx = p + 1;
            if (!--fx_left) { fx = NULL; priority = 0; adlib_write(alFreqH, 0); }
        }
    }
    if (!song.on) return;
    while (song.next <= song.time && song.left > 0) {
        song.next = song.time + song.at[1];
        adlib_write((uint8_t)song.at[0], (uint8_t)(song.at[0] >> 8));
        song.at += 2;
        song.left -= 4;
    }
    song.time++;
    if (song.left <= 0) { song.at = song.start; song.left = song.size; song.time = song.next = 0; }
}

#define PART 32
#define MUSIC 26.0f                             /* a voice at its loudest, of 127; the engine has 16 */
extern "C" int lean_sound(uint8_t *out, int n)
{
    static int part;                            /* of the next tick */
    static float slow;                          /* silence after the last note: the chip rests */
    bool any = song.on || fx;

    for (int k; n > 0; out += k, n -= k) {
        float music[PART] = {};

        k = n < PART ? n : PART;
        for (int at = 0; at < k;) {             /* up to the next tick each */
            int m = (LEAN_SOUND_HZ - part + 699) / 700;

            if (m > k - at) m = k - at;
            adlib_mix(music + at, m);
            at += m;
            part += 700 * m;
            if (part >= LEAN_SOUND_HZ) { part -= LEAN_SOUND_HZ; tick(); }
        }
        for (int i = 0; i < k; i++) {
            int s = 0;

            for (auto &d : digi) if (const uint8_t *p = d.at) {
                any = true;
                /* twice its samples: between two the middle */
                s += ((d.half ? (p[0] + p[1]) / 2 : p[0]) - 128) * d.vol;
                d.half ^= 1;
                if (!d.half && (d.at = p + 1) >= d.end - 1) { d.at = NULL; channelSoundPos[&d - digi].valid = 0; }
            }
            const float m = music[i] * MUSIC;
            if (m > 0.4f || m < -0.4f) slow = 0.0f; else slow += 1.0f;
            s = s / 256 + (int)lrintf(m) + 128;
            out[i] = (uint8_t)(s < 0 ? 0 : s > 255 ? 255 : s);
        }
    }
    return any || slow < 2000.0f;
}

/* ---------------------------------------------------------- sampled sounds */

static void halt(int c) { digi[c].at = NULL; channelSoundPos[c].valid = 0; }
void SD_StopDigitized(void) { for (int i = 0; i < NUM_DIGI_CHANNELS; i++) halt(i); SoundPositioned = false; }
void SD_PrepareSound(int which) { (void)which; }
void SD_SetDigiDevice(SDSMode m) { if (m == DigiMode) return; SD_StopDigitized(); DigiMode = m == sds_PC ? sds_SoundBlaster : m; }

int SD_GetChannelForDigi(int which)
{
    int c = RESERVED;

    if (DigiChannel[which] != -1) return DigiChannel[which];
    for (int i = RESERVED; i < NUM_DIGI_CHANNELS; i++) {
        if (!digi[i].at) return i;
        if (digi[i].started < digi[c].started) c = i;
    }
    return c;
}
void SD_SetPosition(int c, int l, int r)        /* 0 to 15, 0 the loudest */
{
    if (l < 0 || l > 15 || r < 0 || r > 15 || (l == 15 && r == 15)) Quit("SD_SetPosition: Illegal position");
    digi[c].vol = ((15 - l) * 16 + 15 + (15 - r) * 16 + 15) / 2;
}
int SD_PlayDigitized(word which, int l, int r)
{
    if (!DigiMode || which >= DATA_DIGIS) return -1;
    const part_t p = lean_data()->digi[which];
    if (p.size < 4) return -1;
    const int c = SD_GetChannelForDigi(which);

    halt(c);
    fence();
    SD_SetPosition(c, l, r);
    digi[c].half = 0;
    digi[c].end = (const uint8_t *)lean_data() + p.at + p.size;
    digi[c].started = plays++;
    fence();
    digi[c].at = (const uint8_t *)lean_data() + p.at;
    return c;
}

/* ----------------------------------------------------------------- effects */

static void instrument(const Instrument *i)
{
    const uint8_t v[10] = { i->mChar, i->mScale, i->mAttack, i->mSus, i->mWave, i->cChar, i->cScale, i->cAttack, i->cSus, i->cWave };
    static const uint8_t r[5] = { alChar, alScale, alAttack, alSus, alWave };

    for (int k = 0; k < 10; k++) adlib_write((uint8_t)(r[k % 5] + (k < 5 ? 0 : 3)), v[k]);
    adlib_write(alFeedCon, 0);
}
static void fx_stop(void) { fx = NULL; fence(); adlib_write(alFreqH, 0); }

void SD_PositionSound(int l, int r) { left = l; right = r; }
boolean SD_PlaySound(soundnames sound)
{
    const int l = left, r = right;

    left = right = 0;
    if (sound == (soundnames)-1 || (DigiMode == sds_Off && SoundMode == sdm_Off)) return 0;
    if (DigiMode != sds_Off && DigiMap[sound] != -1) {
        SoundPositioned = true;
        return (boolean)(SD_PlayDigitized((word)DigiMap[sound], l, r) + 1);
    }
    const AdLibSound *s = (const AdLibSound *)(const void *)audiosegs[STARTADLIBSOUNDS + sound];
    if (SoundMode == sdm_Off || !s || !s->common.length || s->common.priority < priority) return 0;
    fx_stop();
    fence();
    fx_left = s->common.length;
    fx_block = (uint8_t)((s->block & 7) << 2 | 0x20);
    instrument(&s->inst);
    playing = sound;
    priority = s->common.priority;
    fence();
    fx = s->data;
    return 0;
}
/* The engine waits for it without a pause: here it is (the picture, the pad) */
word SD_SoundPlaying(void)
{
    if (!fx) return 0;
    SDL_Delay(1);
    return (word)playing;
}
void SD_StopSound(void)
{
    SD_StopDigitized();
    fx_stop();
    playing = (soundnames)0;
    priority = 0;
}
void SD_WaitSoundDone(void) { while (SD_SoundPlaying()) SDL_Delay(5); }
boolean SD_SetSoundMode(SDMode m)
{
    SD_StopSound();
    SoundMode = m == sdm_PC ? sdm_AdLib : m;    /* (there is no PC speaker) */
    return true;
}

/* ------------------------------------------------------------------- songs */

void SD_MusicOn(void) { song.on = true; }
int SD_MusicOff(void)
{
    song.on = false;
    fence();
    adlib_write(alEffects, 0);
    for (int i = 1; i < sqMaxTracks; i++) adlib_write((uint8_t)(alFreqH + i), 0);
    return (int)(song.at - song.start);
}
void SD_ContinueMusic(int chunk, int from)
{
    SD_MusicOff();
    if (MusicMode != smm_AdLib) return;
    song.size = CA_CacheAudioChunk(chunk);
    song.start = (const word *)(const void *)audiosegs[chunk];
    if (!song.start) return;
    if (*song.start) song.size = *song.start++;
    song.size &= ~3;
    song.at = song.start;
    song.left = song.size;
    for (int i = 0; i < from && song.left > 4; i += 2) {        /* up to there without its notes: the instruments */
        const uint8_t reg = (uint8_t)song.at[0], val = (uint8_t)(song.at[0] >> 8);

        adlib_write(reg, reg >= 0xb1 && reg <= 0xb8 ? val & 0xdf : reg == 0xbd ? val & 0xe0 : val);
        song.at += 2;
        song.left -= 4;
    }
    song.time = song.next = 0;
    fence();
    if (song.size) SD_MusicOn();
}
void SD_StartMusic(int chunk) { SD_ContinueMusic(chunk, 0); }
void SD_FadeOutMusic(void) { SD_MusicOff(); }
boolean SD_MusicPlaying(void) { return song.on; }
boolean SD_SetMusicMode(SMMode m) { SD_MusicOff(); MusicMode = m; return true; }

void SD_Startup(void)
{
    adlib_reset((float)LEAN_SOUND_HZ);
    for (int &m : DigiMap) m = -1;
    for (int &c : DigiChannel) c = -1;
}
void SD_Shutdown(void) { SD_StopSound(); SD_MusicOff(); }
