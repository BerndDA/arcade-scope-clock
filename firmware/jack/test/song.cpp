/*
 * song OUT: the game's song as the original engine plays it, its player and its exact chip (fmopl.cpp): 16 bits, 44100 Hz,
 * for song.py. In the folder with the game's files. GPL-2.0-or-later, as FITD.
 */
#include "common.h"

unsigned jack_frame(void) { return 1; }
void jack_sound(const unsigned char *, int) {}
void loadMusic(int param, char *song);

int main(int argc, char **argv)
{
    static short s[44100];
    FILE *f = argc > 1 ? fopen(argv[1], "wb") : NULL;

    if (!f) { fprintf(stderr, "usage: song OUT\n"); return 2; }
    g_gameId = JACK;
    initMusicDriver();
    loadMusic(0, loadPak("LISTMUS", 0));
    fadeMusic(0x7F, 0, 0x80);
    for (int i = 0; i < 600 && fadeMusic(0, 0, 0x10) != -1; i++) {
        musicUpdate(NULL, (uint8 *)s, sizeof s);
        fwrite(s, sizeof s, 1, f);
    }
    return fclose(f);
}
