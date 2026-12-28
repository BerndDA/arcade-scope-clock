/*
 * The engine's files (pak.cpp, fileAccess.cpp) and its caches (hqr.cpp), from the data in the flash (data.h): nothing is
 * loaded, only pointed to. Of a body the engine writes the joints: those are in RAM, for all. GPL-2.0-or-later, as FITD.
 */
#include "common.h"
#include "hybrid.h"

#include "data.h"
#include "lean_screen.h"

#define BODIES 48
#define ANIMS  128
#define JOINTS 440              /* of all bodies together (they have 424) */
#define MOST_JOINTS 32          /* of one */

static const data_t *data;

static const data_entry *find(const char *name, int index)
{
    for (uint32_t i = 0; i < data->n; i++) if (data->e[i].index == index && !strcmp(data->e[i].name, name)) return &data->e[i];
    return NULL;
}
static const char *in(const data_entry *e) { return e ? (const char *)data + e->at : NULL; }

const void *lean_data(const char *name, int index, uint32_t *size)
{
    const data_entry *e = find(name, index);

    if (size) *size = e ? e->size : 0;
    return in(e);
}

void lean_free(void *p)
{
#undef free
    if (p && ((const char *)p < (const char *)data || (const char *)p >= (const char *)data + data->size)) free(p);
}

/* ---- .PAK and .ITD ---- */

bool fileExists(const char *name)
{
    const std::string s = name;

    return s.size() > 4 && find(s.substr(0, s.size() - 4).c_str(), s.substr(s.size() - 4) == ".PAK" ? 0 : -1);
}

int getPakSize(const char *name, int index) { const data_entry *e = find(name, index); return e ? (int)e->size : 0; }
unsigned int PAK_getNumFiles(const char *name) { unsigned n = 0; while (find(name, (int)n)) n++; return n ? n - 1 : 0; }     /* (it leaves out the last) */

/* The texts are cut into words where they lie: a copy */
char *loadPak(const char *name, int index)
{
    const data_entry *e = find(name, index);

    if (!e || languageNameString != name) return (char *)in(e);
    char *p = (char *)malloc(e->size + 1);
    memcpy(p, in(e), e->size);
    p[e->size] = 26;                            /* their end, should it be missing */
    return p;
}

int LoadPak(const char *name, int index, char *to)
{
    const int picture = lean_picture(name, index);

    if (picture) { jack_put(to, picture); return 1; }
    const data_entry *e = find(name, index);
    if (!e) return 0;
    memcpy(to, in(e), e->size);
    return 1;
}

void fatalError(int type, const char *name) { lean_stop(name); }
char *CheckLoadMallocPak(const char *name, int index) { char *p = loadPak(name, index); if (!p) fatalError(0, name); return p; }

lean_file *lean_open(const char *name, const char *)
{
    static lean_file f;
    const std::string s = name;
    uint32_t size;

    f.data = (const u8 *)lean_data(s.substr(0, s.find('.')).c_str(), -1, &size);
    f.size = (int)size;
    f.at = 0;
    return f.data ? &f : NULL;
}
int lean_read(void *to, int size, int n, lean_file *f)
{
    const int k = std::min(size * n, f->size - f->at);

    memcpy(to, f->data + f->at, (size_t)k);
    f->at += k;
    return k / size;
}
FILE *Open(const char *name, const char *mode) { return fopen(name, mode); }

char *loadFromItd(const char *name)             /* (VARS is written to) */
{
    lean_file *f = fopen(name, "rb");

    if (!f) { fatalError(0, name); return NULL; }
    fileSize = f->size;
    char *p = (char *)malloc((size_t)f->size);
    memcpy(p, f->data, (size_t)f->size);
    return p;
}

/* ---- The caches: a name's first file, then by number ---- */

template <typename T> struct hqrEntryStruct { const data_entry *first; int n; };

static sBody bodies[BODIES];
static sAnimation anims[ANIMS];
static sHybrid *hybrids[10];
static sGroup joints[JOINTS];

static_assert(sizeof(sPrimitive) == 16 && sizeof(sGroup) == 24 && sizeof(sGroupState) == 16 && sizeof(sFrame) == 16, "as tools/pack.cpp has them");

template <typename P> static const P *part(const void *of, const data_part &p) { return (const P *)((const char *)of + p.at); }

static void bodies_new(const data_entry *first, int n)
{
    sGroup *g = joints;

    for (int i = 0; i < n && i < BODIES; i++) {
        const data_body &d = *(const data_body *)in(first + i);
        sBody &b = bodies[i];

        b.m_flags = d.flags;
        memcpy(&b.m_zv, d.zv, sizeof b.m_zv);
        memcpy(b.m_scratchBuffer.data(), d.scratch, sizeof d.scratch);
        b.startAnim = NULL;
        b.m_vertices = { part<point3dStruct>(&d, d.vertices), d.vertices.n };
        b.m_groupOrder = { part<uint16>(&d, d.order), d.order.n };
        b.m_primitives = { part<sPrimitive>(&d, d.primitives), d.primitives.n };
        if (d.groups.n > MOST_JOINTS || g + d.groups.n > joints + JOINTS) { lean_stop("TOO MANY JOINTS"); return; }
        memcpy((void *)g, part<sGroup>(&d, d.groups), d.groups.n * sizeof *g);
        b.m_groups = { g, d.groups.n };
        g += d.groups.n;
    }
}

template <typename T> hqrEntryStruct<T> *HQR_InitRessource(const char *name, int, int)
{
    auto *h = new hqrEntryStruct<T>{ find(name, 0), 0 };

    while (h->first && h->first + h->n < data->e + data->n && !strcmp(h->first[h->n].name, name)) h->n++;
    if constexpr (std::is_same_v<T, sBody>) bodies_new(h->first, h->n);
    if constexpr (std::is_same_v<T, sAnimation>) for (int i = 0; i < h->n && i < ANIMS; i++) {
        const data_anim &d = *(const data_anim *)in(h->first + i);
        anims[i] = { NULL, d.frames, d.groups, { part<sFrame>(&d, d.frame), d.frame.n } };
    }
    return h;
}

template <typename T> T *HQR_Get(hqrEntryStruct<T> *h, int i)
{
    if (i < 0 || i >= h->n || !h->first[i].size) return NULL;
    if constexpr (std::is_same_v<T, sBody>) return &bodies[i];
    else if constexpr (std::is_same_v<T, sAnimation>) return &anims[i];
    else if constexpr (std::is_same_v<T, sHybrid>) { if (!hybrids[i]) hybrids[i] = new sHybrid((uint8_t *)in(h->first + i), (int)h->first[i].size); return hybrids[i]; }
    else return (T *)in(h->first + i);
}
template <typename T> void HQR_Reset(hqrEntryStruct<T> *h) { if constexpr (std::is_same_v<T, sBody>) bodies_new(h->first, h->n); }
template <typename T> void HQR_Free(hqrEntryStruct<T> *) {}

#define KIND(T) template hqrEntryStruct<T> *HQR_InitRessource(const char *, int, int); template T *HQR_Get(hqrEntryStruct<T> *, int); template void HQR_Free(hqrEntryStruct<T> *); template void HQR_Reset(hqrEntryStruct<T> *)
KIND(char);
KIND(sBody);
KIND(sAnimation);
KIND(sHybrid);

/* The engine's own small blocks: a text being read, a flow's points */
static struct { char *p; int key; } blocks[50];
hqrEntryStruct<char> *HQR_Init(int, int) { return NULL; }
int HQ_Malloc(hqrEntryStruct<char> *, int size)
{
    for (auto &b : blocks) if (!b.p) { b.p = (char *)malloc((size_t)size); b.key = hqrKeyGen++; return b.key; }
    return -1;
}
char *HQ_PtrMalloc(hqrEntryStruct<char> *, int key) { for (auto &b : blocks) if (b.p && b.key == key) return b.p; return NULL; }
void HQ_Free_Malloc(hqrEntryStruct<char> *, int key) { for (auto &b : blocks) if (b.p && b.key == key) { free(b.p); b.p = NULL; } }

/* anim.cpp's: a body's present posture as the frame the next animation begins with */
void StockInterAnim(sFrame &to, sBody *b)
{
    static sGroupState kept[NB_BUFFER_ANIM][MOST_JOINTS];

    if (!(b->m_flags & INFO_ANIM)) return;
    *(u16 *)(void *)(b->m_scratchBuffer.data() + 4) = (u16)timer;
    b->startAnim = &to;
    sGroupState *k = kept[&to - BufferAnim.data()];
    for (size_t i = 0; i < b->m_groups.size(); i++) k[i] = b->m_groups[i].m_state;
    to.m_groups.set(k, b->m_groups.size());
}

/* ---- What is not there ---- */

int makeSave(int) { return 0; }
int restoreSave(int, int) { return 0; }
int initMusicDriver(void) { return 0; }
void playMusic(int n) { currentMusic = (s16)n; }
int fadeMusic(int, int, int) { return -1; }
unsigned int musicChrono;
void playSequence(int, int, int) {}
extern "C" { char homePath[512]; }
int initBgfxGlue(int, char **) { return 1; }

extern "C" int FitdMain(int argc, char *argv[]);
void lean_run(const void *d)
{
    data = (const data_t *)d;
    if (data->magic != DATA_MAGIC) { lean_stop("THE GAME'S DATA IS MISSING"); return; }
    CVars.resize(70);
    currentCVarTable = AITD2KnownCVars;
    FitdMain(0, NULL);
}

const char *lean_where(void)
{
    static char s[80];
    const tObject *o = currentCameraTargetActor >= 0 ? &ListObjets[(size_t)currentCameraTargetActor] : NULL;

    snprintf(s, sizeof s, "room %d camera %d at %d %d heading %d", currentRoom, NumCamera, o ? o->worldX + o->stepX : 0, o ? o->worldZ + o->stepZ : 0, o ? o->beta : 0);
    return s;
}
