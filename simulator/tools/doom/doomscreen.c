/* The title and Doom's menus as strokes, see doomlines.h (doomlines_frame). GPL-2.0-or-later, as Doom. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "doomstat.h"
#include "r_local.h"

#include "doomlines.h"

/* What m_menu.c and d_main.c keep to themselves (no header has it) */
typedef struct { short status; char name[10]; void (*routine)(int); char key; } item_t;
typedef struct menu { short numitems; struct menu *prev; item_t *items; void (*draw)(void); short x, y, last; } menu_t;
extern menu_t *currentMenu, MainDef, EpiDef, NewDef, OptionsDef, SoundDef, LoadDef, SaveDef;
extern short itemOn, whichSkull;
extern int messageToPrint, showMessages, detailLevel, screenSize, mouseSensitivity, saveStringEnter, saveSlot;
extern char *messageString, savegamestrings[10][24], *pagename, *mapnames[], *finaletext;
extern unsigned int finalecount;
extern enum { STAGE_TEXT, STAGE_ART, STAGE_CAST } finalestage;      /* (as f_finale.c's: an enum has one byte on the Pico) */

/* The menus' words are pictures in the WAD */
static const char *const words[][2] = {
    { "M_NGAME", "NEW GAME" }, { "M_OPTION", "OPTIONS" }, { "M_LOADG", "LOAD GAME" }, { "M_SAVEG", "SAVE GAME" },
    { "M_RDTHIS", "READ THIS!" }, { "M_QUITG", "QUIT GAME" },
    { "M_EPI1", "KNEE-DEEP IN THE DEAD" }, { "M_EPI2", "THE SHORES OF HELL" }, { "M_EPI3", "INFERNO" }, { "M_EPI4", "THY FLESH CONSUMED" },
    { "M_JKILL", "I'M TOO YOUNG TO DIE." }, { "M_ROUGH", "HEY, NOT TOO ROUGH." }, { "M_HURT", "HURT ME PLENTY." },
    { "M_ULTRA", "ULTRA-VIOLENCE." }, { "M_NMARE", "NIGHTMARE!" },
    { "M_ENDGAM", "END GAME" }, { "M_MESSG", "MESSAGES:" }, { "M_DETAIL", "GRAPHIC DETAIL:" }, { "M_SCRNSZ", "SCREEN SIZE" },
    { "M_MSENS", "MOUSE SENSITIVITY" }, { "M_SVOL", "SOUND VOLUME" }, { "M_SFXVOL", "SFX VOLUME" }, { "M_MUSVOL", "MUSIC VOLUME" },
};

int doomlines_speaker = -1;

static const char *word(const char *lump)
{
    if (doomlines_speaker >= 0 && !strcasecmp(lump, "M_DETAIL")) return "SPEAKER:";
    for (size_t i = 0; i < sizeof words / sizeof words[0]; i++) if (!strcasecmp(words[i][0], lump)) return words[i][1];
    return "";
}

/* "E1M1: Hangar", without its number */
static const char *level_name(int i)
{
    const char *s = mapnames[wminfo.epsd * 9 + i], *colon = strchr(s, ':');

    return colon ? colon + 2 : s;
}

static void centred(const char *s, float y, float h) { doomlines_text(s, -doomlines_text_width(s, h) / 2.0f, y, h, DOOMLINES_OWN); }

/*
 * The title's picture, drawn by hand over the original (TITLEPIC, 320 x 200; its pixels are 1.2 times as high as wide):
 * the logo, and the marine with his two guns in front of it. Polylines, each ended by END.
 */
#define END -1.0f, -1.0f
#define PIXEL_TALL 1.2f

static const float logo[] = {
    /* D */
    41, 6, 92, 6, 96, 11, 96, 88, 40, 115, 41, 6, END,
    58, 20, 75, 20, 75, 65, 58, 74, 58, 20, END,
    /* O */
    100, 11, 104, 6, 151, 6, 155, 11, 155, 78, 128, 98, 100, 78, 100, 11, END,
    119, 20, 136, 20, 136, 74, 119, 65, 119, 20, END,
    /* O */
    158, 11, 162, 6, 208, 6, 212, 11, 212, 78, 183, 97, 158, 78, 158, 11, END,
    177, 20, 193, 20, 193, 65, 177, 74, 177, 20, END,
    /* M */
    218, 6, 242, 6, 251, 31, 258, 6, 283, 6, 283, 115, 267, 104, 267, 50, 251, 95, 236, 33, 236, 92, 218, 78, 218, 6, END,
};

static const float marine[] = {
    /* helmet, its side, visor, eyes, mask */
    90, 69, 103, 68, 112, 69.5f, 118, 75, 123, 83, 127, 95, 123, 98, 123, 104, 117, 107, 109, 110, 99, 109, 88, 105, 80, 99.5f, 74, 93, 77, 85, 79, 77, 90, 69, END,
    94, 75, 96, 87, 90, 97, 95, 107, END,
    97, 87, 121, 87, 121, 94, 117, 99, 103, 99, 97, 94, 97, 87, END,
    101, 92, 106, 93, END, 112, 93, 116, 92, END,
    105, 99, 105, 107, 117, 107, 116, 99, END,
    107, 102.5f, 114, 102.5f, END, 107, 105, 113, 105, END,
    /* shirt: the shoulder and sleeve on the left, the hem, the right side, the other shoulder and sleeve, the chest */
    77, 101, 62, 114, 55, 125, 55, 132, 64, 145, 70, 150, 70, 142, 86, 133, 100, 135, 86, 121, 72, 117, END,
    100, 135, 106, 150, 112, 140, 135, 134, 158, 138, 144.5f, 112, 141, 104.5f, 132, 102, 119, 105, END,
    126, 86, 139, 85.5f, 151, 90, 163, 102, 153, 110, 144.5f, 112, END,
    /* arms and gloves */
    70, 148, 80, 155, 94, 169, 104.5f, 177, END, 106, 147, 117, 160, 118, 167, 109, 171, 105, 178, 110, 188, END,
    163, 103, 172, 120, 189, 129, 198, 139, 188, 149, 170, 142, 156, 128, END, 198, 139, 208, 139, END,
    /* belly, belt */
    112, 140, 111, 155, 118, 158, END, 147, 138, 146, 146, 141, 152, END, 119, 152, 138, 146, END,
    141, 152, 157, 144, 169, 156, 155, 163, END, 149, 148, 162, 159, END,
    /* legs */
    169, 156, 177, 165, 178, 177, 173, 184, END, 90, 169, 72, 179, 66, 188, END,
    /* chaingun and its fire */
    118, 167, 118, 159, 130, 156, 142, 155, 153, 165, 164, 175, 177, 188, END,
    118, 167, 125, 177, 137, 188, END, 130, 162, 157, 188, END, 137, 158, 168, 188, END, 125, 177, 142, 165, END,
    177, 188, 181, 177, 184, 184, 196, 178, 190, 188, END,
    /* shotgun: over it, under it, its rings, the stock */
    208, 139, 228, 132, 268, 114.5f, 297, 101, 298, 98, 308, 95, 312, 99, 307, 108, 274.5f, 121, 230, 141, 221, 153, 201, 158, 187, 167, 180, 176, 178, 162, 188, 149, END,
    268, 114.5f, 274.5f, 121, END, 228, 132, 230, 141, END, 272, 116, 300, 104, 297, 101, END,
};

/* What of the logo he hides */
static const float hides[] = {
    90, 69, 103, 68, 112, 69.5f, 118, 75, 123, 83, 139, 85.5f, 151, 90, 163, 102, 172, 120, 189, 129, 198, 139, 178, 188, 66, 188, 55, 132, 55, 125, 62, 114, 77, 101, 74, 93, 77, 85, 79, 77, 90, 69, END,
    208, 139, 228, 132, 268, 114.5f, 297, 101, 312, 99, 307, 108, 274.5f, 121, 230, 141, 221, 153, 208, 139, END,
};

static int hidden(float x, float y)
{
    for (size_t i = 0; i < sizeof hides / sizeof hides[0]; i += 2) {
        int in = 0;

        for (; hides[i + 2] >= 0.0f; i += 2) {
            const float x1 = hides[i], y1 = hides[i + 1], x2 = hides[i + 2], y2 = hides[i + 3];

            if ((y1 > y) != (y2 > y) && x < x1 + (x2 - x1) * (y - y1) / (y2 - y1)) in = !in;
        }
        i += 2;                                                 /* on its END */
        if (in) return 1;
    }
    return 0;
}

/* The pixel x0, y0 comes to x, y; size: picture units a pixel. behind: only what the marine leaves */
static void drawing(const float *p, size_t n, float x0, float y0, float x, float y, float size, int behind, int part)
{
    for (size_t i = 0; i + 3 < n; i += 2) {
        if (p[i] < 0.0f || p[i + 2] < 0.0f) continue;
        const float dx = p[i + 2] - p[i], dy = p[i + 3] - p[i + 1];
        const int steps = behind ? 1 + (int)hypotf(dx, dy) : 1;
        int from = -1;

        for (int k = 0; k <= steps; k++) {
            const float m = ((float)k + 0.5f) / (float)steps;
            const int on = k < steps && !(behind && hidden(p[i] + dx * m, p[i + 1] + dy * m));

            if (on && from < 0) from = k;
            if (!on && from >= 0) {
                const float a = (float)from / (float)steps, b = (float)k / (float)steps;

                doomlines_put(DOOMLINES_LINE, 0xff, part, x + (p[i] + dx * a - x0) * size, y - (p[i + 1] + dy * a - y0) * size * PIXEL_TALL,
                              x + (p[i] + dx * b - x0) * size, y - (p[i + 1] + dy * b - y0) * size * PIXEL_TALL);
                from = -1;
            }
        }
    }
}
#define COUNT_OF(a) (sizeof (a) / sizeof (a)[0])

/* The cursor: Doom's skull, its eyes glowing now and then; its middle at x, y */
static void skull(float x, float y, int glow)
{
    static const float jaw[] = { -.075f, .015f, -.058f, -.035f, -.040f, -.042f, -.036f, -.085f, .036f, -.085f, .040f, -.042f, .058f, -.035f, .075f, .015f };

    doomlines_put(DOOMLINES_ELLIPSE, 0x0f, DOOMLINES_OWN, x, y + 0.015f, 0.075f, 0.075f);
    for (int i = 0; i + 3 < (int)COUNT_OF(jaw); i += 2)
        doomlines_put(DOOMLINES_LINE, 0xff, DOOMLINES_OWN, x + jaw[i], y + jaw[i + 1], x + jaw[i + 2], y + jaw[i + 3]);
    for (int k = -1; k < 2; k += 2) {
        doomlines_put(DOOMLINES_ELLIPSE, 0xff, DOOMLINES_OWN, x + 0.031f * (float)k, y, 0.019f, 0.017f);
        if (glow) doomlines_put(DOOMLINES_ELLIPSE, 0xff, DOOMLINES_OWN, x + 0.031f * (float)k, y, 0.007f, 0.007f);
    }
    doomlines_put(DOOMLINES_LINE, 0xff, DOOMLINES_OWN, x, y - 0.058f, x, y - 0.085f);
}

/* n of most, as a slider */
static void slider(float x, float y, float w, int n, int most)
{
    const float at = x + w * (float)(n < 0 ? 0 : n > most ? most : n) / (float)most;

    doomlines_put(DOOMLINES_LINE, 0xff, DOOMLINES_DIM, x, y, x + w, y);
    doomlines_put(DOOMLINES_LINE, 0xff, DOOMLINES_DIM, x, y - 0.03f, x, y + 0.03f);
    doomlines_put(DOOMLINES_LINE, 0xff, DOOMLINES_DIM, x + w, y - 0.03f, x + w, y + 0.03f);
    doomlines_put(DOOMLINES_ELLIPSE, 0xff, DOOMLINES_OWN, at, y, 0.022f, 0.035f);
}

/* The questions ("are you sure ..."): their lines, broken where they get too long for the round screen */
static void message(void)
{
    char line[16][32];
    int n = 0, at = 0;
    const char *s = messageString;

    memset(line, 0, sizeof line);
    while (*s && n < 16) {
        const size_t word = strcspn(s, " \n");

        if (at && at + (int)word + 1 > 26) { n++; at = 0; if (n == 16) break; }
        if (at && word) line[n][at++] = ' ';
        for (size_t i = 0; i < word && at < 31; i++) line[n][at++] = s[i];
        s += word;
        if (*s == '\n') { n++; at = 0; }
        if (*s) s++;
    }
    if (at) n++;
    for (int i = 0; i < n; i++) centred(line[i], 0.17f * ((float)(n - 1) / 2.0f - (float)i) - 0.05f, 0.10f);
}

static int menu(void)
{
    const menu_t *m = currentMenu;
    const boolean files = m == &LoadDef || m == &SaveDef;
    const char *title = m == &EpiDef ? "WHICH EPISODE?" : m == &NewDef ? "CHOOSE SKILL LEVEL" : m == &OptionsDef ? "OPTIONS" : m == &SoundDef ? "SOUND VOLUME"
        : m == &LoadDef ? "LOAD GAME" : m == &SaveDef ? "SAVE GAME" : NULL;
    const float h = files ? 0.085f : 0.105f, pitch = m == &OptionsDef || m == &MainDef ? 0.19f : 0.21f;
    float wide = files ? 1.4f : 0.0f, y;

    if (m != &MainDef && !title) return -1;                     /* the help */
    for (int i = 0; i < m->numitems && !files; i++) wide = fmaxf(wide, doomlines_text_width(word(m->items[i].name), h) + (m == &OptionsDef && (i == 1 || i == 2) ? 0.42f : 0.0f));
    const float x = -wide / 2.0f + 0.09f;                       /* with the skull in front in the middle */

    if (m == &MainDef) {
        drawing(logo, COUNT_OF(logo), 161.5f, 6.0f, 0.0f, 0.98f, 0.0050f, 0, DOOMLINES_THINGS);
        y = 0.12f;
    } else {
        y = pitch * (float)(m->numitems - 1) / 2.0f - (doomlines_wide ? 0.20f : 0.12f);
        centred(title, y + 0.36f, 0.13f);
    }
    for (int i = 0; i < m->numitems; i++, y -= pitch) {
        const item_t *it = &m->items[i];

        if (files) {
            const char *s = savegamestrings[i];

            doomlines_text(s, x, y, h, i == itemOn ? DOOMLINES_OWN : DOOMLINES_THINGS);
            doomlines_put(DOOMLINES_LINE, 0xff, DOOMLINES_DIM, x, y - 0.045f, x + wide, y - 0.045f);
            if (saveStringEnter && i == saveSlot) {             /* where the next letter goes */
                const float e = x + (*s ? doomlines_text_width(s, h) + 0.03f : 0.0f);

                doomlines_put(DOOMLINES_LINE, 0xff, DOOMLINES_OWN, e, y, e + 0.05f, y);
            }
        } else doomlines_text(word(it->name), x, y, h, DOOMLINES_THINGS);
        if (!files && it->status < 0 && *it->name)              /* not on the Pico: crossed out */
            doomlines_put(DOOMLINES_LINE, 0xff, DOOMLINES_DIM, x - 0.03f, y + h / 2.0f, x + doomlines_text_width(word(it->name), h) + 0.03f, y + h / 2.0f);
        if (m == &OptionsDef && i == 1) doomlines_text(showMessages ? "ON" : "OFF", x + wide - 0.33f, y, h, DOOMLINES_OWN);
        if (m == &OptionsDef && i == 2) doomlines_text(doomlines_speaker >= 0 ? doomlines_speaker ? "ON" : "OFF" : detailLevel ? "LOW" : "HIGH", x + wide - 0.33f, y, h, DOOMLINES_OWN);
        if (m == &OptionsDef && i == 4) slider(x, y + 0.06f, 0.9f, screenSize, 8);
        if (m == &OptionsDef && i == 6) slider(x, y + 0.06f, 0.9f, mouseSensitivity, 9);
        if (m == &SoundDef && i == 1) slider(x, y + 0.06f, 0.9f, sfxVolume, 15);
        if (m == &SoundDef && i == 3) slider(x, y + 0.06f, 0.9f, musicVolume, 15);
        if (i == itemOn) skull(x - 0.14f, y + h / 2.0f, whichSkull);
    }
    return 0;
}

/* After a level: what was found, and where it goes on. (Doom counts the numbers up; here they are there at once) */
static void intermission(void)
{
    static const char *const what[] = { "KILLS", "ITEMS", "SECRETS" };
    const wbplayerstruct_t *p = &wminfo.plyr[wminfo.pnum];
    const int got[] = { p->skills, p->sitems, p->ssecret }, all[] = { wminfo.maxkills, wminfo.maxitems, wminfo.maxsecret };
    char s[48];
    float y = 0.36f;
    const float side = doomlines_wide ? 0.95f : 0.72f;

    centred(level_name(wminfo.last), 0.80f, 0.13f);
    centred("FINISHED", 0.62f, 0.075f);
    for (int i = 0; i < 3; i++, y -= 0.20f) {
        doomlines_text(what[i], -side, y, 0.095f, DOOMLINES_THINGS);
        snprintf(s, sizeof s, "%d/%d", got[i], all[i]);
        doomlines_text(s, side - doomlines_text_width(s, 0.095f), y, 0.095f, DOOMLINES_OWN);
    }
    const int t = p->stime / TICRATE, par = wminfo.partime / TICRATE;
    snprintf(s, sizeof s, "TIME %d:%02d   PAR %d:%02d", t / 60, t % 60, par / 60, par % 60);
    centred(s, y - 0.02f, 0.085f);
    centred("NEXT", -0.66f, 0.07f);
    centred(level_name(wminfo.next), -0.84f, 0.10f);
}

/* The episode's end: its text as it is typed, the last five lines; then the logo */
static void finale(void)
{
    char line[5][48];
    int n = 0, at = 0, left = ((int)finalecount - 10) / 3;      /* f_finale.c's TEXTSPEED */

    if (finalestage != STAGE_TEXT || !finaletext) {
        drawing(logo, COUNT_OF(logo), 161.5f, 6.0f, 0.0f, 0.60f, 0.0075f, 0, DOOMLINES_THINGS);
        centred("THE END", -0.55f, 0.13f);
        return;
    }
    memset(line, 0, sizeof line);
    for (const char *s = finaletext; *s && left > 0; s++, left--) {
        if (*s == '\n') { n++; at = 0; memset(line[n % 5], 0, sizeof line[0]); }
        else if (at < (int)sizeof line[0] - 1) line[n % 5][at++] = *s;
    }
    for (int i = n < 4 ? 0 : n - 4; i <= n; i++) centred(line[i % 5], 0.17f * (float)((n < 4 ? 0 : n - 4) + 2 - i), 0.072f);
}

#ifdef DOOMLINES_DIRECT
/* On the Pico there is no picture to show instead of these two: the help, with its pad's buttons, and the credits */
static void help(void)
{
    static const char *const pad[][2] = { { "A", "FIRE, CHOOSE" }, { "B", "OPEN, BACK" }, { "B HELD", "SIDEWAYS" }, { "SELECT", "NEXT WEAPON" }, { "START", "MAP" }, { "VOLUME", "RUN, WALK" }, { "MENU", "MENU" } };

    centred("HELP", 0.80f, 0.13f);
    for (int i = 0; i < (int)COUNT_OF(pad); i++) {
        doomlines_text(pad[i][0], -0.85f, 0.48f - 0.18f * (float)i, 0.08f, DOOMLINES_OWN);
        doomlines_text(pad[i][1], -0.18f, 0.48f - 0.18f * (float)i, 0.08f, DOOMLINES_THINGS);
    }
}
#endif

static void title(void)
{
    /* (on a scope as large as it gets, down to its lower edge) */
    const float x0 = doomlines_wide ? 176.0f : 161.5f, y = doomlines_wide ? 0.93f : 0.74f, size = doomlines_wide ? 0.0090f : 0.0083f;

    drawing(marine, COUNT_OF(marine), x0, 6.0f, 0.0f, y, size, 0, DOOMLINES_THINGS);
    drawing(logo, COUNT_OF(logo), x0, 6.0f, 0.0f, y, size, 1, DOOMLINES_WALLS);
}

int doomlines_frame(doomlines_shape_t *out, int max)
{
    if (messageToPrint) {
        doomlines_begin(out, max);
        message();
        return doomlines_count();
    }
    if (menuactive) {
        doomlines_begin(out, max);
#ifdef DOOMLINES_DIRECT
        if (menu() < 0) help();
        return doomlines_count();
#else
        return menu() < 0 ? -1 : doomlines_count();
#endif
    }
    if (gamestate == GS_LEVEL && automapactive) {
        doomlines_begin(out, max);
        doomlines_map();
        return doomlines_count();
    }
    if (gamestate == GS_INTERMISSION || gamestate == GS_FINALE) {
        doomlines_begin(out, max);
        if (gamestate == GS_FINALE) finale();
        else intermission();
        return doomlines_count();
    }
#ifdef DOOMLINES_DIRECT
    if (gamestate == GS_DEMOSCREEN) {
#else
    if (gamestate == GS_DEMOSCREEN && pagename && !strcasecmp(pagename, "TITLEPIC")) {
#endif
        doomlines_begin(out, max);
        title();
        return doomlines_count();
    }
    /* the engine's lists are those of the picture just drawn; strokes need its full width */
    if (gamestate == GS_LEVEL && viewwidth == SCREENWIDTH && ds_p > drawsegs) return doomlines_shapes(out, max);
    return -1;
}
