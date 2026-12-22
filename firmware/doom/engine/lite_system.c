/*
 * The rest of what Doom asks of a computer: instead of i_system.c, m_config.c, statdump.c, i_scale.c and
 * i_endoom.c. No files: the settings keep their defaults, a saved game can't be opened. GPL-2.0-or-later.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "doomstat.h"
#include "i_system.h"
#include "m_config.h"
#include "statdump.h"

#include "lite.h"

byte *I_ZoneBase(int *size) { return lite_zone(size); }
void I_AtExit(atexit_func_t f, boolean on_error) { (void)f; (void)on_error; }
void I_Tactile(int on, int off, int total) { (void)on; (void)off; (void)total; }
boolean I_ConsoleStdout(void) { return false; }
void I_PrintBanner(char *t) { (void)t; }
void I_PrintDivider(void) {}
void I_PrintStartupBanner(char *t) { (void)t; }
void I_Quit(void) { lite_quit(); }
void I_Error(char *f, ...)
{
    static char s[160];
    va_list a;

    va_start(a, f);
    vsnprintf(s, sizeof s, f, a);
    va_end(a);
    lite_fail(s);
}

/* What Doom read at address 0 under DOS (6.22) */
boolean I_GetMemoryValue(unsigned int at, void *value, int size)
{
    static const byte dos[10] = { 0x57, 0x92, 0x19, 0x00, 0xF4, 0x06, 0x70, 0x00, 0x16, 0x00 };

    if (at + (unsigned)size > sizeof dos) return false;
    memcpy(value, dos + at, (size_t)size);
    return true;
}

char *configdir = "";
void M_LoadDefaults(void) {}
void M_SaveDefaults(void) {}
void M_SaveDefaultsAlternate(char *a, char *b) { (void)a; (void)b; }
void M_SetConfigDir(char *d) { (void)d; }
void M_SetConfigFilenames(char *a, char *b) { (void)a; (void)b; }
void M_BindVariable(char *n, void *v) { (void)n; (void)v; }
boolean M_SetVariable(char *n, char *v) { (void)n; (void)v; return false; }
int M_GetIntVariable(char *n) { (void)n; return 0; }
const char *M_GetStrVariable(char *n) { (void)n; return NULL; }
float M_GetFloatVariable(char *n) { (void)n; return 0.0f; }
char *M_GetSaveGameDir(char *n) { (void)n; return ""; }

void StatCopy(wbstartstruct_t *s) { (void)s; }
void StatDump(void) {}
void I_Endoom(byte *d) { (void)d; }
boolean lite_file_exists(char *n) { (void)n; return true; }     /* for d_iwad.c: "doom1.wad" */
