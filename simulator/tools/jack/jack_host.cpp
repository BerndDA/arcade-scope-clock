/*
 * Jack in the Dark without a window, for still.js: jack_host OUT FRAMES [KEYS], in the folder with the game's files.
 * Runs the game a tick a frame and writes at each of FRAMES (100,200 or "all", without pictures): u32 frame, u32
 * shapes, u32 the same again, u32 microseconds, the shapes (20 bytes each) and the game's own picture (640 x 400,
 * 4 bytes a pixel: B G R 0). KEYS: U40,.20,S5: up held for 40 frames, none for 20, space for 5; also D L R, N Enter,
 * E Esc, B back in the inventory, several at once as in US30. FRAMES "rooms": the pictures of all cameras instead, nobody in them.
 * JACK_WHERE=1: prints where the one played is, to find a way for KEYS. JACK_SOUNDS=FILE: the game's sounds, each u32
 * frame, u32 bytes and a VOC file.
 * GPL-2.0-or-later, as FITD.
 */
#include "common.h"

#include <chrono>

#include "jackart.h"
#include "jackfly.h"
#include "jacklines.h"
#include "jacksys.h"

static FILE *file;
static const char *frames, *keys;
static bool all, where;
static FILE *sounds;
static unsigned frame;
static bool steering = getenv("JACK_WAY") != NULL;

static void write_out(void)
{
    static doomlines_shape_t s[DOOMLINES_MAX];
    static uint8_t picture[JACK_W * JACK_H * 4];
    const auto a = std::chrono::steady_clock::now();
    const uint32_t n = (uint32_t)jacklines_shapes(s, DOOMLINES_MAX);
    const uint32_t h[4] = { frame, n, n, (uint32_t)std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - a).count() };

    fwrite(h, sizeof h, 1, file);
    fwrite(s, sizeof s[0], n, file);
    if (all) return;
    jack_picture(picture);
    fwrite(picture, 1, sizeof picture, file);
}

/* JACK_WAY=x,z;x,z: once the keys are used up, the one played is steered along these points (in the game's units, all
   rooms in one space, as in jackfly.h); the frames end there. x,z,N: stands there N frames; @x,z,N: turns to look at that
   point, then stands N frames. A point is given up after JACK_PATIENCE frames (1500) without getting nearer */
static bool steer(void)
{
    static const char *way = getenv("JACK_WAY");
    static const unsigned patience = getenv("JACK_PATIENCE") ? (unsigned)atoi(getenv("JACK_PATIENCE")) : 1500;
    static float nearest = 1e9f;
    static unsigned since, stand;
    static bool walks;
    static int turns;
    float x, z;
    unsigned wait = 0;

    if (frame < stand) return true;
    if (!way || currentCameraTargetActor < 0) return false;
    const bool look = *way == '@';
    if (sscanf(way + look, "%f,%f,%u", &x, &z, &wait) < 2) return false;
    if (!since) since = frame;
    const tObject &o = ListObjets[(size_t)currentCameraTargetActor];
    const roomDataStruct &r = roomDataTable[(size_t)currentRoom];
    const float dx = x - (float)(o.worldX + o.stepX + r.worldX * 10), dz = z - (float)(o.worldZ + o.stepZ - r.worldZ * 10), d = hypotf(dx, dz);
    const int want = (int)lrintf(atan2f(dx, -dz) * 162.97466f), off = ((want - o.beta + 512) & 1023) - 512;
    const bool there = look ? abs(off) < 16 : d < 250.0f;

    if (d < nearest - 20.0f) { nearest = d; since = frame; }
    if (there || frame - since > patience) {
        printf("%u %s %.0f %.0f\n", frame, there ? "at" : "never reached", (double)x, (double)z);
        way = strchr(way, ';');
        if (way) way++;
        nearest = 1e9f;
        since = frame;
        stand = frame + wait;
        if (wait || !way) { walks = false; turns = 0; }
        return way != NULL || wait;
    }
    /* starts late and ends late, so that the steps and turns don't stutter */
    if (abs(off) < 10) turns = 0; else if (abs(off) > 36 || look) turns = off > 0 ? 4 : 8;
    if (look || abs(off) > 200) walks = false; else if (abs(off) < 100) walks = true;
    JoyD = (char)(turns | (walks ? 1 : 0));
    return true;
}

static void press(void)
{
    static unsigned until;

    if (jackfly_on()) { until++; return; }                      /* a flight between two cameras: the game waits */

    if (frame < until) return;                                  /* the one before is still held */
    JoyD = Click = key = 0;
    if (!*keys) { steering = steer(); return; }
    for (; *keys && !(*keys >= '0' && *keys <= '9'); keys++) switch (*keys) {
        case 'U': JoyD |= 1; break;
        case 'D': JoyD |= 2; break;
        case 'L': JoyD |= 4; break;
        case 'R': JoyD |= 8; break;
        case 'S': Click = 1; break;
        case 'N': key = 0x1c; break;
        case 'E': key = 0x1b; break;
        case 'B': key = 1; break;
        default: break;
    }
    until = frame + (unsigned)strtoul(keys, (char **)&keys, 10);
}

static void rooms(void)
{
    static char picture[1 << 18];
    const int n = (int)PAK_getNumFiles("CAMERA16") + 1;          /* (it leaves out the last) */

    memset(jack_masks, 0, sizeof jack_masks);
    for (int i = 0; i < n; i++) {
        if (getPakSize("CAMERA16", i) < 64000 + 768 || getPakSize("CAMERA16", i) > (int)sizeof picture || !LoadPak("CAMERA16", i, picture)) continue;
        memcpy(physicalScreen, picture, 64000);
        copyPalette(picture + 64000, currentGamePalette);
        convertPaletteIfRequired(currentGamePalette);
        memcpy(jack_palette, currentGamePalette.data(), sizeof jack_palette);
        frame = (unsigned)i;
        uint32_t r[JACKART_ROWS];
        jackart_rows(physicalScreen, r);
        printf("rows %d:", i);
        for (uint32_t v : r) printf(" 0x%08x,", v);
        printf("\n");
        write_out();
    }
}

unsigned jack_frame(void)
{
    frame++;
    if (!strcmp(frames, "rooms")) { rooms(); fclose(file); exit(0); }
    if (all) {
        write_out();
    } else {
        char *end;
        const unsigned long next = strtoul(frames, &end, 10);

        if (frame >= next) {
            write_out();
            if (*end != ',') { fclose(file); exit(0); }
            frames = end + 1;
        }
    }
    if (where && !jackfly_on() && frame % 10 == 0 && currentCameraTargetActor >= 0) {
        const tObject &o = ListObjets[(size_t)currentCameraTargetActor];

        printf("%u room %d camera %d at %d %d heading %d\n", frame, currentRoom, NumCamera, o.worldX + o.stepX, o.worldZ + o.stepZ, o.beta);
    }
    static bool flight;
    if (where && jackfly_on() != flight) printf("%u %s\n", frame, (flight = !flight) ? "flight" : "there");
    press();
    if (all && !*keys && !steering && !JoyD && !Click && !key) { fclose(file); exit(0); }     /* all: as long as there are keys */
    return 1;
}

void jack_sound(const unsigned char *voc, int size)
{
    const uint32_t h[2] = { frame, (uint32_t)size };

    if (!sounds) return;
    fwrite(h, sizeof h, 1, sounds);
    fwrite(voc, 1, (size_t)size, sounds);
}

int main(int argc, char **argv)
{
    if (argc < 3 || !(file = fopen(argv[1], "wb"))) {
        fprintf(stderr, "usage: jack_host OUT FRAME[,FRAME...]|all|rooms [KEYS]\n");
        return 2;
    }
    frames = argv[2];
    keys = argc > 3 ? argv[3] : "";
    all = !strcmp(frames, "all");
    where = getenv("JACK_WHERE") != NULL;
    if (getenv("JACK_SOUNDS")) sounds = fopen(getenv("JACK_SOUNDS"), "wb");
    doomlines_wide = getenv("JACKLINES_WIDE") != NULL;
    if (getenv("JACKLINES_ROOM")) jackroom_orbits = atoi(getenv("JACKLINES_ROOM"));
    jack_run();
    return 0;
}
