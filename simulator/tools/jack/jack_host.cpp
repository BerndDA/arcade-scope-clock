/*
 * Jack in the Dark without a window, for still.js: jack_host OUT FRAMES [KEYS], in the folder with the game's files.
 * Runs the game a tick a frame and writes at each of FRAMES (100,200 or "all", without pictures): u32 frame, u32
 * shapes, u32 the same again, u32 microseconds, the shapes (20 bytes each) and the game's own picture (640 x 400,
 * 4 bytes a pixel: B G R 0). KEYS: U40,.20,S5: up held for 40 frames, none for 20, space for 5; also D L R, N Enter,
 * E Esc, B back in the inventory, several at once as in US30. FRAMES "rooms": the pictures of all cameras instead, nobody in them.
 * JACK_WHERE=1: prints where the one played is, to find a way for KEYS. JACK_SOUNDS=FILE: the game's sounds, each u32
 * frame, u32 bytes and a VOC file.
 * JACK_TICKS=4: so many of the game's 60ths of a second a frame, as on the clock.
 * JACK_DEMO=1: the demo (jackdemo.h) instead of KEYS, to the game's end. JACK_RECORD=FILE: writes the keys for it.
 * GPL-2.0-or-later, as FITD.
 */
#include "common.h"

#include <chrono>
#include <string>

#include "jackart.h"
#include "jackdemo.h"
#include "jackfly.h"
#include "jacklines.h"
#include "jacksys.h"

static FILE *file;
static const char *frames, *keys;
static bool all, where;
extern int timerSaved;                          /* gameTime.cpp: a window is open */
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

/* JACK_TRACE=1: what changes in the game: its variables, things, the inventory, its messages */
static const char *text(int i)
{
    static char s[100];
    const textEntryStruct *t = i > 0 ? getTextFromIdx(i) : NULL;

    snprintf(s, sizeof s, "%s", t ? (const char *)t->textPtr : "-");
    s[strcspn(s, "\r\n")] = 0;
    return s;
}
static void trace(void)
{
    static std::vector<int> was, wasv;
    static const textEntryStruct *said[5];
    std::vector<int> v;

    if (!vars || ListWorldObjets.empty()) return;
    for (int i = 0; i < 52; i++) v.push_back(vars[i]);
    for (size_t i = 0; i < v.size() && !wasv.empty(); i++) if (v[i] != wasv[i]) printf("%u var %zu: %d -> %d\n", frame, i, wasv[i], v[i]);
    wasv = v;
    v.clear();
    for (size_t i = 0; i < 33; i++) {
        const tWorldObject &o = ListWorldObjets[i];
        const int a[6] = { o.stage, o.room, o.foundFlag, o.objIndex >= 0 ? ListObjets[(size_t)o.objIndex].bodyNum : o.body, o.objIndex >= 0 ? ListObjets[(size_t)o.objIndex].life : o.life, o.objIndex >= 0 ? ListObjets[(size_t)o.objIndex].trackMode : 0 };
        const bool there = was.size() > 6 * i + 5;

        if (!there || memcmp(a, &was[6 * i], sizeof a)) {
            int x = o.x, z = o.z;
            if (o.objIndex >= 0) { x = ListObjets[(size_t)o.objIndex].worldX; z = ListObjets[(size_t)o.objIndex].worldZ; }
            const int in = o.objIndex >= 0 ? currentRoom : o.room;          /* what is near is placed in the room one is in */
            if (in >= 0 && (size_t)in < roomDataTable.size()) { x += roomDataTable[(size_t)in].worldX * 10; z -= roomDataTable[(size_t)in].worldZ * 10; }
            printf("%u thing %zu (%s): stage %d room %d flag %04x body %d life %d track %d found life %d at %d %d\n", frame, i, text(o.foundName), a[0], a[1], a[2] & 0xffff, a[3], a[4], a[5], o.foundLife, x, z);
        }
        v.insert(v.end(), a, a + 6);
    }
    was = v;
    for (int i = 0; i < 5; i++) {
        if (messageTable[i].string && messageTable[i].string != said[i]) printf("%u says: %s\n", frame, (const char *)messageTable[i].string->textPtr);
        said[i] = messageTable[i].string;
    }
    static bool names;
    if (!names) for (int i = 0; i < 11; i++) printf("action %d: %s\n", i, text(23 + i));
    names = true;
    static int had = -1;
    if (numObjInInventoryTable[currentInventory] != had) {
        had = numObjInInventoryTable[currentInventory];
        printf("%u has", frame);
        for (int i = 0; i < had; i++) printf(" %d", inventoryTable[currentInventory][i]);
        printf("\n");
    }
}

/* JACK_WAY=x,z;x,z: once the keys are used up, the one played is steered along these points (in the game's units, all
   rooms in one space, as in jackfly.h); the frames end there. x,z,N: stands there N frames; @x,z,N: turns to look at that
   point, then stands N frames; >x,z,N: walks towards it for N frames, or until something is in the way; !KEYS: keys, as at the
   start; *: until the one played may move again, windows confirmed; ~, =: from here on what he finds he leaves, takes; +THING,ACTION: from the inventory (the numbers JACK_TRACE prints). A point is given up after JACK_PATIENCE frames (1500) without getting nearer */
static std::string use(const char *s)
{
    int thing = 0, act = 0, row = -1, line = 0;
    /* so that one can follow: in frames, 15 a second (JACK_TICKS=4) */
    static const std::string look = ",.24,", next = ",.9,", sure = ",.18,";
    std::string k = "N1" + look;

    sscanf(s, "%d,%d", &thing, &act);
    for (int i = 0; i < numObjInInventoryTable[currentInventory]; i++) if (inventoryTable[currentInventory][i] == thing) row = i;
    if (row < 0) { printf("%u hasn't got %d\n", frame, thing); return "."; }
    for (int i = 0; i < act; i++) if (ListWorldObjets[(size_t)thing].foundFlag & 1 << i) line++;
    for (int i = 0; i < row; i++) k += "D1" + next;
    k += sure.substr(1) + "S1" + look;
    for (int i = 0; i < line; i++) k += "D1" + next;
    return k + (line ? sure.substr(1) : "") + "S1,.2,";
}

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

    /* You find: read it, take it (or leave it: ~; take again: =) */
    static bool leave;
    static unsigned found;

    if (!timerSaved) found = 0;
    else {
        if (!found) { found = frame; walks = false; turns = 0; }
        const unsigned t = frame - found;
        if (leave && t >= 18 && t < 20) JoyD = 4;
        if (t == (leave ? 32 : 24)) Click = 1;
        since++;
        stand += stand > frame;
        return true;
    }
    if (frame < stand) return true;
    if (way && (*way == '~' || *way == '=')) {
        leave = *way == '~';
        way = strchr(way, ';');
        if (way) way++;
    }
    if (!way || !*way || currentCameraTargetActor < 0) return false;
    if (*way == '*') {                          /* until he may move again, confirming windows after a while */
        static unsigned from;

        if (!from) from = frame;
        if (vars[24] == 0 || frame - from < 3) { Click = (frame - from) % 45 == 40; return true; }
        from = 0;
        printf("%u free\n", frame);
        way = strchr(way, ';');
        if (way) way++;
        since = 0;
        return way != NULL;
    }
    if (*way == '!' || *way == '+') {           /* keys, or a thing from the inventory */
        const char *end = strchr(way, ';');
        const size_t n = end ? (size_t)(end - way - 1) : strlen(way + 1);
        static std::string held;

        held = *way == '+' ? use(way + 1) : std::string(way + 1, n);
        printf("%u keys %.*s\n", frame, (int)n + 1, way);
        way = end ? end + 1 : NULL;
        walks = false;
        turns = 0;
        since = 0;
        nearest = 1e9f;
        keys = held.c_str();
        return true;
    }
    const bool look = *way == '@', push = *way == '>';
    if (sscanf(way + (look || push), "%f,%f,%u", &x, &z, &wait) < 2) return false;
    if (!since) since = frame;
    const tObject &o = ListObjets[(size_t)currentCameraTargetActor];
    const roomDataStruct &r = roomDataTable[(size_t)currentRoom];
    const float dx = x - (float)(o.worldX + o.stepX + r.worldX * 10), dz = z - (float)(o.worldZ + o.stepZ - r.worldZ * 10), d = hypotf(dx, dz);
    const int want = (int)lrintf(atan2f(dx, -dz) * 162.97466f), off = ((want - o.beta + 512) & 1023) - 512;
    static float before;                        /* pushing at something is no good to look at */
    static unsigned blocked;
    blocked = push && walks && fabsf(d - before) < 1.0f ? blocked + 1 : 0;
    before = d;
    const bool there = look ? abs(off) < 24 : push ? frame - since >= wait || blocked > 9 : d < 250.0f;

    if (d < nearest - 20.0f && !push) { nearest = d; since = frame; }
    if (push) wait = 0;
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
    static const bool traced = getenv("JACK_TRACE") != NULL;
    if (traced) trace();
    static bool flight;
    if (where && jackfly_on() != flight) printf("%u %s\n", frame, (flight = !flight) ? "flight" : "there");
    static const unsigned step = getenv("JACK_TICKS") ? (unsigned)atoi(getenv("JACK_TICKS")) : 1;
    if (jackdemo_on()) return step;
    press();
    if (all && !*keys && !steering && !JoyD && !Click && !key) { fclose(file); exit(0); }     /* all: as long as there are keys */
    return step;
}

void jack_sound(const unsigned char *voc, int size)
{
    const uint32_t h[2] = { frame, (uint32_t)size };

    if (!sounds) return;
    fwrite(h, sizeof h, 1, sounds);
    fwrite(voc, 1, (size_t)size, sounds);
}

/* JACK_RECORD: pairs of what is held and for how many frames */
static FILE *record;
static void note(int k)
{
    static int was = -1;
    static unsigned n, pairs;

    if (n && (k != was || n == 255)) { fprintf(record, "%d,%u,%s", was, n, ++pairs % 16 ? "" : "\n"); n = 0; }
    was = k;
    n++;
}
static void end_record(void)
{
    note(-1);
    fclose(record);
}
static void keep_keys(void) { note((JoyD & 15) | (Click ? 16 : 0) | (key == 0x1c ? 32 : 0)); }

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
    if (getenv("JACK_DEMO")) jackdemo_start();
    if (getenv("JACK_RECORD") && (record = fopen(getenv("JACK_RECORD"), "w"))) { jack_record = keep_keys; atexit(end_record); }
    jack_run();
    fclose(file);
    return 0;
}
