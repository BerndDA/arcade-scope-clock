/*
 * The engine's files and pages (id_ca.cpp, id_pm.cpp, datadir.cpp), its choice of the game's version and its settings,
 * from the data in the flash (data.h): nothing is loaded, only pointed to. GPL-2.0, as Intenseflow.
 */
#include <stdarg.h>

#include "wl_def.h"
#undef abs

#include "data.h"
#include "lean_game.h"

int mapon;
word *mapsegs[MAPPLANES];
byte *audiosegs[NUMSNDCHUNKS], *grsegs[NUMCHUNKS];
char extension[5], graphext[5], audioext[5];
int numEpisodesMissing;
int ChunksInFile, PMSpriteStart = 106, PMSoundStart;            /* (only wolflines.cpp's sheet and DOORWALL use them) */
bool PMSoundInfoPagePadded;
uint8_t **PMPages;
const gamelayout_t *gamelayout;

static const data_t *data;
static const uint8_t *in(uint32_t at) { return at ? (const uint8_t *)data + at : NULL; }

const data_t *lean_data(void) { return data; }
const uint8_t *wolftrace_sprite(int shape) { return shape >= 0 && shape < NUMSPRITES_LOGICAL ? in(data->trace[shape]) : NULL; }

/* What came from the flash can't be freed; the few that the engine allocates itself are none of these */
extern "C" void lean_free(void *p)
{
#undef free
    if (p && ((const uint8_t *)p < (const uint8_t *)data || (const uint8_t *)p >= (const uint8_t *)data + data->size)) free(p);
}

void CA_Startup(void)
{
    static word planes[MAPPLANES][maparea];

    for (int p = 0; p < MAPPLANES; p++) mapsegs[p] = planes[p];
    pictable = (pictabletype *)(void *)in(data->pictable);
    mapon = -1;
}
void CA_Shutdown(void) {}
void CA_CacheGrChunk(int c) { grsegs[c] = (byte *)in(data->gr[c]); }       /* (a picture: nothing) */
int32_t CA_CacheAudioChunk(int c) { audiosegs[c] = (byte *)in(data->audio[c].at); return (int32_t)data->audio[c].size; }
void CA_LoadAllSounds(void) { for (int i = 0; i < NUMSOUNDS; i++) CA_CacheAudioChunk(STARTADLIBSOUNDS + i); }
boolean CA_LoadFile(const char *name, memptr *p) { (void)name; *p = NULL; return false; }
boolean CA_WriteFile(const char *name, void *p, int32_t n) { (void)name; (void)p; (void)n; return false; }
void CA_CannotOpen(const char *name) { Quit("Can't open %s!\n", name); }

void CA_CacheMap(int m)
{
    mapon = m;
    for (int p = 0; p < MAPPLANES; p++) {
        const word *r = m >= 0 && m < DATA_MAPS ? (const word *)(const void *)in(data->map[m][p]) : NULL;

        if (!r) Quit("There is no level %d in this version", m + 1);
        for (int i = 0; i < maparea; r += 2) for (int n = r[0]; n > 0 && i < maparea; n--) mapsegs[p][i++] = r[1];
    }
}

/* wl_menu.cpp's: which game this is */
extern int color_hlite[], color_norml[];
extern char endStrings[9][80];
void CheckForEpisodes(void)
{
    static const char *const ends[9] = { WOLF_ENDSTR1, WOLF_ENDSTR2, WOLF_ENDSTR3, WOLF_ENDSTR4, WOLF_ENDSTR5, WOLF_ENDSTR6, WOLF_ENDSTR7, WOLF_ENDSTR8, WOLF_ENDSTR9 };

    gamelayout = &gamelayouts[data->layout];
    strcpy(extension, gamelayout->ext);
    strcpy(graphext, gamelayout->ext);
    strcpy(audioext, gamelayout->ext);
    color_hlite[0] = color_norml[0] = DEACTIVE;
    for (int i = 0; i < 9; i++) strcpy(endStrings[i], ends[i]);
    numEpisodesMissing = gamelayout->upload ? 5 : 0;
}

/* wl_main.cpp's: no files, so what can't be done on the clock is grey in the menu */
extern CP_itemtype MainMenu[];
extern boolean mouseenabled, joystickenabled, always_run, crosshair;
void SetupSaveGames(void) {}
void ReadConfig(void)
{
    MainMenu[2].active = MainMenu[3].active = MainMenu[4].active = MainMenu[5].active = 0;      /* controls, load, save, the view's size */
    mouseenabled = joystickenabled = always_run = crosshair = false;
    viewsize = 21;                                              /* all of the screen: the status is drawn over it */
    SD_SetMusicMode(smm_AdLib);
    SD_SetSoundMode(sdm_AdLib);
    SD_SetDigiDevice(sds_SoundBlaster);
}
void WriteConfig(void) {}
boolean SaveTheGame(FILE *f, int x, int y) { (void)f; (void)x; (void)y; return false; }
boolean LoadTheGame(FILE *f, int x, int y) { (void)f; (void)x; (void)y; return false; }
void DoJukebox(void) {}
void FinishSignon(void) { SETFONTCOLOR(0, 15); }

/* Quit() has its words for a window of SDL's */
static char why[160];
bool lean_message(const char *s) { snprintf(why, sizeof why, "%s", s); return true; }
extern "C" void lean_exit(int code)
{
    if (code) lean_stop(why);
    lean_quit();
}

int wolf_main(int argc, char **argv);
extern "C" void lean_run(const void *d)
{
    static char name[] = "wolf";
    static char *args[] = { name, NULL };

    data = (const data_t *)d;
    if (data->magic != DATA_MAGIC) lean_stop("The game's data is missing");
    wolf_main(1, args);
    lean_quit();
}

extern "C" int lean_level(void) { return ingame || demoplayback ? gamestate.mapon + 1 : 0; }

void PM_Startup(void) {}
void PM_Shutdown(void) {}
