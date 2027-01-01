/*
 * The lean engine without a Pico: lean_host DATA OUT KEYS: every frame as its strokes, in the form of
 * simulator/tools/jack/jack_host.cpp ("all") and with its KEYS, for compare.py. The data is mapped read only, as the
 * flash is. SOUND=FILE: the sound, too (8 bits, LEAN_SOUND_HZ). JACK_FOLLOW=1: the camera behind. KEYS "song": only the song, to OUT, for song.py. GPL-2.0-or-later, as FITD.
 */
#include <fcntl.h>
#ifdef __APPLE__
#include <malloc/malloc.h>
#else
#include <malloc.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>

#include "doomlines.h"
#include "jackfly.h"
#include "jacklines.h"
#include "lean_game.h"

extern "C" void playMusic(int n);

static FILE *file, *sound;
static const char *keys;
static unsigned frame;
static size_t heap, heap_before;                /* built for 32 bits: about the Pico's */

static size_t in_use(void)
{
#ifdef __APPLE__
    malloc_statistics_t t;
    malloc_zone_statistics(NULL, &t);
    return t.size_in_use;
#else
    return mallinfo2().uordblks;
#endif
}

static void end(const char *why)
{
    const int *m = lean_most();

    fclose(file);
    fprintf(stderr, "%s after %u frames; at most %d faces and lines, %d points, %d bodies; left out %d\n", why, frame, m[0], m[1], m[2], m[3]);
    if (heap > heap_before) fprintf(stderr, "heap %zu KB\n", (heap - heap_before) / 1024);      /* (the sanitizer has its own) */
    _Exit(0);
}

/* The next samples into a file, 8 bits a sample */
static bool heard(FILE *f, int n)
{
    int16_t s[256];
    uint8_t b[256];
    const bool is = lean_sound(s, n);

    for (int i = 0; i < n; i++) b[i] = (uint8_t)(is ? (s[i] >> 8) + 128 : 128);
    fwrite(b, 1, (size_t)n, f);
    return is;
}

unsigned lean_frame(void)
{
    static doomlines_shape_t s[DOOMLINES_MAX];
    static unsigned until;
    static bool idle;

    if (!strcmp(keys, "song")) {
        playMusic(-1);
        playMusic(0);
        for (int i = 0; i < 600 * LEAN_SOUND_HZ / 256 && heard(file, 256); i++) ;
        fclose(file);
        _Exit(0);
    }
    const uint32_t n = (uint32_t)jacklines_shapes(s, DOOMLINES_MAX), h[4] = { ++frame, n, n, 0 };

    fwrite(h, sizeof h, 1, file);
    fwrite(s, sizeof s[0], n, file);
    lean_most();
    heap = std::max(heap, in_use());
    if (sound) heard(sound, LEAN_SOUND_HZ / 60);
    if (lean_demo_on()) return 1;
    if (jackfly_on()) until++;                                  /* the game waits, and so do the keys */
    else if (frame >= until) {
        int joy = 0, key = 0;
        bool click = false;

        idle = !*keys;
        for (; *keys && !(*keys >= '0' && *keys <= '9'); keys++) switch (*keys) {
            case 'U': joy |= 1; break;
            case 'D': joy |= 2; break;
            case 'L': joy |= 4; break;
            case 'R': joy |= 8; break;
            case 'S': click = true; break;
            case 'N': key = 0x1c; break;
            case 'E': key = 0x1b; break;
            case 'B': key = 1; break;
            default: break;
        }
        if (*keys) until = frame + (unsigned)strtoul(keys, (char **)&keys, 10);
        lean_keys(joy, click, key);
    }
    if (idle) end("the keys' end");
    return 1;
}
void lean_quit(void) { end("quit"); }
void lean_demo(void) { end("the demo"); }
void lean_stop(const char *why) { fprintf(stderr, "stopped: %s\n", why); _Exit(1); }

int main(int argc, char **argv)
{
    struct stat st;

    if (argc < 4) { fprintf(stderr, "usage: lean_host DATA OUT KEYS\n"); return 2; }
    const int d = open(argv[1], O_RDONLY);
    if (d < 0 || fstat(d, &st)) { perror(argv[1]); return 1; }
    if (!(file = fopen(argv[2], "wb"))) { perror(argv[2]); return 1; }
    if (getenv("SOUND")) sound = fopen(getenv("SOUND"), "wb");
    keys = argv[3];
    lean_follow(getenv("JACK_FOLLOW") != NULL);
    if (!strcmp(keys, "demo")) lean_demo_start();
    heap_before = in_use();
    lean_run(mmap(NULL, (size_t)st.st_size, PROT_READ, MAP_PRIVATE, d, 0));
    end("over");
}
