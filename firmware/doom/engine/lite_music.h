/* Doom's songs (MUS lumps, read in place) in the manner of a SID: lite_music.c. GPL-2.0-or-later. */
#ifndef LITE_MUSIC_H
#define LITE_MUSIC_H
#include <stdint.h>

#define MUSIC_HZ 11025

void music_start(const uint8_t *mus, int loop);         /* NULL: silence */
int music_mix(float *out, int n);                       /* adds n samples, about -1 to 1; 0: no song. May interrupt music_start */
#endif
