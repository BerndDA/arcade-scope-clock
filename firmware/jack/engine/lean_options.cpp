/*
 * What the game's menu lets one choose here, in the places of what we have cut out of it (engine.txt): how loud the song
 * and the sounds are, whose camera. Left and right change it; main.c keeps it. GPL-2.0-or-later, as FITD.
 */
#include "common.h"

#include "jackfly.h"
#include "jacklines.h"
#include "lean_screen.h"

#define OPTIONS_MAGIC 0x314f434a                /* "JCO1" */
#define LOUDEST 10
enum { CONTINUE, MUSIC = 2, SOUNDS, CAMERA, DEMO, QUIT };         /* the menu's rows */

static struct { uint32_t magic; uint8_t music, sounds, follow, none; } now = { OPTIONS_MAGIC, LOUDEST, LOUDEST, 1, 0 };
static float music_gain = 1.0f, sound_gain = 1.0f;

float lean_music_gain(void) { return music_gain; }
float lean_sound_gain(void) { return sound_gain; }

/* As loud as it seems, not as it is: by the square */
static float gain(int n) { return (float)(n * n) * (1.0f / (LOUDEST * LOUDEST)); }
static void use(void)
{
    music_gain = gain(now.music);
    sound_gain = gain(now.sounds);
    jackfly_follow = now.follow;
}

void lean_options_load(const uint8_t *kept)
{
    auto was = now;

    memcpy(&was, kept, sizeof was);
    if (was.magic == OPTIONS_MAGIC && was.music <= LOUDEST && was.sounds <= LOUDEST && was.follow <= 1) now = was;
    use();
}
void lean_options_keep(uint8_t *kept) { memcpy(kept, &now, sizeof now); }
void lean_follow(bool on) { now.follow = on; use(); }

int lean_next(int row, int by)
{
    static const int8_t rows[] = { CONTINUE, MUSIC, SOUNDS, CAMERA, DEMO, QUIT };
    const int n = (int)sizeof rows;

    for (int i = 0; i < n; i++) if (rows[i] == row) return rows[(i + by + n) % n];
    return CONTINUE;
}

void lean_option(int row, int y, int chosen)
{
    char s[32];

    if (row == CAMERA) snprintf(s, sizeof s, "CAMERA %s", now.follow ? "BEHIND" : "FIXED");
    else if (row == DEMO) snprintf(s, sizeof s, "DEMO");
    else {
        const int n = row == MUSIC ? now.music : now.sounds;
        if (n) snprintf(s, sizeof s, "%s %d", row == MUSIC ? "MUSIC" : "SOUNDS", n); else snprintf(s, sizeof s, "%s OFF", row == MUSIC ? "MUSIC" : "SOUNDS");
    }
    jacklines_option(160, y + row * 16, s, row == chosen);
}

void lean_change(int row, int by)
{
    if (row == CAMERA) now.follow = !now.follow;
    else if (row == MUSIC || row == SOUNDS) {
        uint8_t &n = row == MUSIC ? now.music : now.sounds;
        n = (uint8_t)std::clamp(n + by, 0, LOUDEST);
    }
    use();
    if (row == SOUNDS) lean_sound_again();      /* so one hears it */
}
