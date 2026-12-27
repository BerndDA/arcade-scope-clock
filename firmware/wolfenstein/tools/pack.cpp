/*
 * wolf_pack OUT: the shareware's files for the Pico (../engine/data.h). Runs in the original engine, once it has
 * loaded everything: simulator/tools/wolfenstein/build.js builds it. GPL-2.0, as Intenseflow.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

#include "wl_def.h"
#undef abs

#include "wolftrace.h"
#include "../engine/data.h"

int wolf_main(int argc, char **argv);
void engine_ThreeDRefresh(void);
void ThreeDRefresh(void) { engine_ThreeDRefresh(); }
void wolf_ack(void) {}
typedef struct { uint32_t startpage, length; } digi_t;          /* id_sd.cpp's */

extern int numEpisodesMissing;

static const char *out_name;
static std::vector<uint8_t> out;
static uint32_t put(const void *p, size_t n)
{
    while (out.size() % 4) out.push_back(0);
    const uint32_t at = (uint32_t)out.size();
    out.insert(out.end(), (const uint8_t *)p, (const uint8_t *)p + n);
    return at;
}

void wolf_pack(int k)                                           /* in place of the round of demos */
{
    static data_t d;
    size_t was;
    int n_sprites = 0;
    const auto told = [&](const char *what) { printf("%-10s %7zu\n", what, out.size() - was); was = out.size(); };

    (void)k;
    out.resize(sizeof d);
    was = 0;
    told("tables");
    d.magic = DATA_MAGIC;
    d.layout = (uint32_t)(gamelayout - gamelayouts);
    d.pictable = put(pictable, sizeof *pictable * NUMPICS);
    for (int f = STARTFONT; f < STARTFONT + NUMFONT; f++) {
        CA_CacheGrChunk(f);
        d.gr[f] = put(grsegs[f], sizeof(fontstruct));
    }
    for (int c = T_HELPART; c <= T_ENDART6; c++) {
        if (gamelayout->gfxmap[c] == -1 || c > T_ENDART6 - numEpisodesMissing) continue;
        CA_CacheGrChunk(c);
        const char *t = (const char *)grsegs[c];
        if (!t) continue;
        if (c >= T_DEMO0 && c <= T_DEMO3) d.gr[c] = put(t, (size_t)((uint8_t)t[1] | (uint8_t)t[2] << 8));
        else if (const char *e = strstr(t, "^E")) { std::vector<char> s(t, e + 2); s.push_back(0); s.push_back(0); d.gr[c] = put(s.data(), s.size()); }
    }
    told("texts");
    SD_SetSoundMode(sdm_AdLib);
    CA_LoadAllSounds();                                         /* unpacks them */
    for (int c = STARTADLIBSOUNDS; c < NUMSNDCHUNKS; c++) {
        if (c >= STARTDIGISOUNDS && c < STARTMUSIC) continue;
        const int32_t n = CA_CacheAudioChunk(c);                /* (the sounds are there already, in their other form) */
        if (n <= 0 || !audiosegs[c]) continue;
        d.audio[c].size = (uint32_t)n + (c < STARTDIGISOUNDS ? (uint32_t)sizeof(AdLibSound) - ORIG_ADLIBSOUND_SIZE : 0);
        d.audio[c].at = put(audiosegs[c], d.audio[c].size);
        if (c == STARTDIGISOUNDS - 1) told("AdLib");
    }
    told("songs");
    const uint16_t *info = (const uint16_t *)(const void *)PM_GetPage(ChunksInFile - 1);
    for (int i = 0; i < DATA_DIGIS; i++) {
        bool used = false;                                      /* (the shareware's list has more than its file) */
        for (int k = 0; k < LASTSOUND; k++) used |= DigiMap[k] == i;
        if (!used) continue;
        const uint8_t *p = PM_GetSound(info[2 * i]);
        const int next = info[2 * i + 2] ? PMSoundStart + info[2 * i + 2] : ChunksInFile - 1;
        uint32_t n = (uint32_t)(PMPages[next < ChunksInFile - 1 ? next : ChunksInFile - 1] - p);        /* (as SDL_SetupDigi has it) */
        if (n >= 0x10000 && (n & 0xffff) < info[2 * i + 1]) n -= 0x10000;
        n = (n & 0xffff0000u) | info[2 * i + 1];
        d.digi[i] = { put(p, n), n };
        d.digis = (uint32_t)i + 1;
        if (getenv("PACK_TELL")) printf("  digi %d: %u\n", i, (unsigned)n);
    }
    told("digis");
    for (int s = 0; s < NUMSPRITES_LOGICAL; s++) {
        const int page = PMSpriteStart + gamelayout->sprmap[s];
        if (gamelayout->sprmap[s] == -1 || PMPages[page + 1] - PMPages[page] < 100) continue;       /* (missing in the shareware) */
        const uint8_t *t = wolftrace_sprite(s);
        if (!t) continue;
        n_sprites++;
        const uint8_t *h = t + WOLFTRACE_HEAD;
        uint32_t n = 0;
        n = (uint32_t)(h[2 * WOLFTRACE_LEVELS] | h[2 * WOLFTRACE_LEVELS + 1] << 8);     /* the end */
        d.trace[s] = put(t, n);
    }
    told("traces");
    printf("  of %d sprites\n", n_sprites);
    for (int m = 0; m < (gamelayout->upload ? 10 : DATA_MAPS); m++) {
        CA_CacheMap(m);
        for (int p = 0; p < MAPPLANES; p++) {
            std::vector<uint16_t> r;
            for (int i = 0, n; i < maparea; i += n) {
                for (n = 1; i + n < maparea && mapsegs[p][i + n] == mapsegs[p][i]; n++) {}
                r.push_back((uint16_t)n);
                r.push_back(mapsegs[p][i]);
            }
            d.map[m][p] = put(r.data(), r.size() * 2);
        }
    }
    told("maps");
    put(NULL, 0);
    d.size = (uint32_t)out.size();
    memcpy(out.data(), &d, sizeof d);
    FILE *f = fopen(out_name, "wb");
    if (!f || fwrite(out.data(), 1, out.size(), f) != out.size() || fclose(f)) { perror(out_name); _Exit(1); }
    printf("%-10s %7zu\n", "all", out.size());
    fflush(stdout);
    _Exit(0);
}

int main(int argc, char **argv)
{
    if (argc < 3) { fprintf(stderr, "usage: wolf_pack OUT CONFIGDIR\n"); return 2; }
    static char a0[] = "wolf", a1[] = "--demotest", a2[] = "--configdir", a3[] = "--nowait";
    char *a[] = { a0, a1, a2, argv[2], NULL };
    (void)a3;
    out_name = argv[1];
    setenv("SDL_VIDEODRIVER", "dummy", 1);
    setenv("SDL_AUDIODRIVER", "dummy", 1);
    setenv("SDL_RENDER_DRIVER", "software", 1);
    return wolf_main(4, a);
}
