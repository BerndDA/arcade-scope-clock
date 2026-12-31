/*
 * pack OUT [LANGUAGE]: the game's data for the flash (engine/data.h), in the folder with its files, read by the original
 * engine: bodies and animations in the lean one's structs, the pictures as the strokes jacklines.cpp takes of them (by
 * hand or traced), the masks as runs. LANGUAGE: ENGLISH, DEUTSCH, FRANCAIS, ITALIANO, ESPAGNOL. GPL-2.0-or-later, as FITD.
 */
#include "common.h"

#include <map>

#include "jackfly.h"
#include "jackroom.h"
#include "jacksys.h"

#include "../engine/data.h"
#include "../engine/view.h"

sBody *createBodyFromPtr(void *ptr);
sAnimation *createAnimationFromPtr(void *ptr, int size);

unsigned jack_frame(void) { return 1; }
void jack_sound(const unsigned char *, int) {}

/* As engine/config.h's changes make vars.h and anim.h (engine.txt) */
struct state_t { int16_t type; point3dStruct delta; lean_maybe<point3dStruct> rotate; };
struct group_t { int16_t start, vertices, base; int8_t org, group; state_t state; };
struct frame_t { uint16_t time; point3dStruct step; lean_near<state_t> groups; };

typedef std::vector<uint8_t> bytes;
static struct file_t { std::string name; int index; bytes b; } one;
static std::vector<file_t> files;

static void even(bytes &b) { while (b.size() & 3) b.push_back(0); }
template <typename T> static uint32_t put(bytes &b, const T *p, size_t n)
{
    even(b);
    const uint32_t at = (uint32_t)b.size();

    b.insert(b.end(), (const uint8_t *)p, (const uint8_t *)(p + n));
    return at;
}
/* an array's place, from where its lean_near lies */
template <typename T> static void place(bytes &b, uint32_t field, uint32_t at, size_t n) { const lean_near<T> x = { (int32_t)(at - field), (uint32_t)n }; memcpy(&b[field], &x, sizeof x); }

static void add(const char *name, int index, const bytes &b) { files.push_back({ name, index, b }); }

static state_t state(sGroupState s)
{
    state_t o = {};

    o.type = s.m_type;
    o.delta = s.m_delta;
    if (s.m_rotateDelta) { o.rotate.v = *s.m_rotateDelta; o.rotate.there = 1; }
    return o;
}

static bytes body(void *raw)
{
    sBody *s = createBodyFromPtr(raw);
    data_body d = {};
    bytes b(sizeof d);
    std::vector<group_t> g;
    bytes p(2);                                 /* data.h */
    unsigned most = 0;

    if (s->m_scratchBuffer.size() > sizeof d.scratch) { fprintf(stderr, "pack: scratch of %zu bytes\n", s->m_scratchBuffer.size()); exit(1); }
    d.flags = s->m_flags;
    memcpy(d.zv, &s->m_zv, sizeof d.zv);
    memcpy(d.scratch, s->m_scratchBuffer.data(), s->m_scratchBuffer.size());
    for (sGroup &x : s->m_groups) g.push_back({ x.m_start, x.m_numVertices, x.m_baseVertices, x.m_orgGroup, x.m_numGroup, state(x.m_state) });
    for (sPrimitive &x : s->m_primitives) {
        const int type = x.m_type == processPrim_PolyTexture9 || x.m_type == processPrim_PolyTexture10 ? primTypeEnum_Poly : x.m_type;
        const size_t n = type == primTypeEnum_Poly ? x.m_points.size() : type == primTypeEnum_Line ? 2 : 1;

        if (type > primTypeEnum_Zixel || type == primTypeEnum_Disk || type == primTypeEnum_Cylinder || n > 20 || s->m_vertices.size() > 256) { fprintf(stderr, "pack: a face of type %d, %zu corners\n", type, n); exit(1); }
        p.insert(p.end(), { (uint8_t)(type << 5 | n), x.m_color, x.m_material });
        for (size_t i = 0; i < n; i++) p.push_back((uint8_t)x.m_points[i]);
        if (type == primTypeEnum_Sphere) { p.push_back((uint8_t)x.m_size); p.push_back((uint8_t)(x.m_size >> 8)); most = std::max<unsigned>(most, x.m_size); }
        if (type == primTypeEnum_Zixel) most = std::max(most, 20u);
    }
    p[0] = (uint8_t)most;
    p[1] = (uint8_t)(most >> 8);
    d.vertices = { put(b, s->m_vertices.data(), s->m_vertices.size()), (uint32_t)s->m_vertices.size() };
    d.order = { put(b, s->m_groupOrder.data(), s->m_groupOrder.size()), (uint32_t)s->m_groupOrder.size() };
    d.groups = { put(b, g.data(), g.size()), (uint32_t)g.size() };
    d.primitives = { put(b, p.data(), p.size()), (uint32_t)s->m_primitives.size() };
    memcpy(b.data(), &d, sizeof d);
    return b;
}

static bytes animation(void *raw, int size)
{
    sAnimation *s = createAnimationFromPtr(raw, size);
    data_anim d = { s->m_numFrames, s->m_numGroups, {} };
    bytes b(sizeof d);
    std::vector<frame_t> f;

    for (sFrame &x : s->m_frames) f.push_back({ x.m_timestamp, x.m_animStep, {} });
    d.frame = { put(b, f.data(), f.size()), (uint32_t)f.size() };
    for (size_t i = 0; i < f.size(); i++) {
        std::vector<state_t> g;
        for (sGroupState &x : s->m_frames[i].m_groups) g.push_back(state(x));
        const uint32_t at = put(b, g.data(), g.size());
        place<state_t>(b, d.frame.at + (uint32_t)(i * sizeof(frame_t) + offsetof(frame_t, groups)), at, g.size());
    }
    memcpy(b.data(), &d, sizeof d);
    return b;
}

/* Its strokes; most: the orbits for them, if they are traced */
static bytes picture(char *raw)
{
    static uint32_t none[320 * 200];
    palette_t pal;
    const jack_mark *m;
    bytes b;

    copyPalette(raw + 64000, pal);
    convertPaletteIfRequired(pal);
    const int n = jackroom_marks((const uint8_t *)raw, pal[0].data(), none, &m);
    put(b, m, (size_t)n);
    return b;
}

/* As main.cpp's loadMask() reads them, for a camera's rooms: u32 where each room's table is, in it where each mask is */
static bytes mask(const uint8_t *raw, const cameraDataStruct &camera)
{
    const auto w = [](const uint8_t *p) { return (uint32_t)(p[0] | p[1] << 8); };
    const auto l = [](const uint8_t *p) { return READ_LE_U32((void *)p); };
    const uint32_t rooms = camera.numViewedRooms;
    bytes b(rooms * 4);

    for (uint32_t r = 0; r < rooms; r++) {
        const uint8_t *room = raw + l(raw + 4 * r);
        const uint32_t n = (uint32_t)camera.viewedRoomTable[r].masks.size();     /* (the file has "rien" for none) */
        std::vector<uint32_t> at(n);
        const uint32_t table = put(b, at.data(), n);

        for (uint32_t k = 0; k < n; k++) {
            const uint8_t *p = room + l(room + 4 * k);
            const uint32_t x1 = w(p), y1 = w(p + 2), high = w(p + 10);
            std::vector<uint16_t> o = { (uint16_t)y1, (uint16_t)high, 0 }, runs;

            p += 12;
            for (uint32_t y = 0; y < high; y++) {
                uint32_t x = x1;
                for (uint32_t i = w(p), first = (p += 2, 1); i > 0; i--, p += 2, first = 0) {
                    x += p[0];
                    if (p[1] && !first && !runs.empty() && runs.back() == x && o.back() < runs.size() / 2) runs.back() = (uint16_t)(x + p[1]);
                    else if (p[1]) { runs.push_back((uint16_t)x); runs.push_back((uint16_t)(x + p[1])); }
                    x += p[1];
                }
                o.push_back((uint16_t)(runs.size() / 2));
            }
            o.insert(o.end(), runs.begin(), runs.end());
            at[k] = put(b, o.data(), o.size());
        }
        memcpy(&b[table], at.data(), 4 * n);
        memcpy(&b[4 * r], &table, 4);
    }
    return b;
}

static bytes plain(const char *p, size_t n) { return bytes((const uint8_t *)p, (const uint8_t *)p + n); }

int main(int argc, char **argv)
{
    const std::string language = argc > 2 ? argv[2] : "ENGLISH";
    std::map<std::string, size_t> sum;

    if (argc < 2) { fprintf(stderr, "usage: pack OUT [LANGUAGE]\n"); return 2; }
    g_gameId = JACK;
    HQ_Bodys = HQR_InitRessource<sBody>("LISTBODY", 37000, 50);
    HQ_Anims = HQR_InitRessource<sAnimation>("LISTANIM", 30000, 80);
    LoadEtage(16);                              /* the game's only floor */
    for (const std::string name : { "LISTBODY", "LISTANIM", "LISTLIFE", "LISTTRAK", "LISTHYB", "LISTMAT", "LISTSAMP", "LISTMUS", "ETAGE16", "MASK16", "ANIM16", "CAMERA16", "ITD_RESS", language.c_str() }) {
        const int n = (int)PAK_getNumFiles(name.c_str()) + 1;    /* (it leaves out the last) */

        if (!fileExists((name + ".PAK").c_str())) { fprintf(stderr, "pack: no %s.PAK here\n", name.c_str()); return 1; }
        for (int i = 0; i < n; i++) {
            char *p = loadPak(name.c_str(), i);
            const int size = getPakSize(name.c_str(), i);

            if (!p) { add(name.c_str(), i, {}); continue; }
            add(name.c_str(), i, name == "LISTBODY" ? body(p) : name == "LISTANIM" ? animation(p, size) : name == "MASK16" ? mask((const uint8_t *)p, g_currentFloorCameraData[(size_t)i])
                : name == "CAMERA16" || (name == "ITD_RESS" && i >= 2) ? picture(p) : plain(p, (size_t)size));
        }
    }
    for (const char *name : { "OBJETS", "VARS", "DEFINES", "PRIORITY" }) {
        char *p = loadFromItd((std::string(name) + ".ITD").c_str());
        add(name, -1, plain(p, (size_t)fileSize));
    }
    uint32_t size;
    const fly_data *fly = jackfly_make(&size);
    if (!fly) { fprintf(stderr, "pack: no flights\n"); return 1; }
    add("FLIGHTS", -1, plain((const char *)fly, size));

    bytes o(sizeof(data_t) + files.size() * sizeof(data_entry));
    std::vector<data_entry> e(files.size());
    for (size_t i = 0; i < files.size(); i++) {
        strncpy(e[i].name, files[i].name.c_str(), sizeof e[i].name - 1);
        e[i].index = files[i].index;
        e[i].size = (uint32_t)files[i].b.size();
        e[i].at = put(o, files[i].b.data(), files[i].b.size());
        even(o);
        sum[files[i].name] += files[i].b.size();
    }
    const uint32_t head[3] = { DATA_MAGIC, (uint32_t)o.size(), (uint32_t)files.size() };
    memcpy(o.data(), head, sizeof head);
    memcpy(o.data() + sizeof(data_t), e.data(), e.size() * sizeof e[0]);
    FILE *f = fopen(argv[1], "wb");
    if (!f || fwrite(o.data(), 1, o.size(), f) != o.size() || fclose(f)) { perror(argv[1]); return 1; }
    for (const auto &[name, n] : sum) printf("%s %zu, ", name.c_str(), n);
    printf("together %zu bytes\n", o.size());
}
