/*
 * The engine's config.h (each of its files begins with it): no window, no debugger, and what its files find instead of
 * memory they would fill. GPL-2.0-or-later, as FITD.
 */
#pragma once

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <algorithm>
#include <array>
#include <string>
#include <vector>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int8_t s8;
typedef int16_t s16;
typedef int32_t s32;

#define rand jack_rand                          /* jackdemo.h: the same on the Mac and here */
extern "C" int jack_rand(void);

#define ASSERT(e)
#define ASSERT_PTR(e)

#include "view.h"
#include "lean_game.h"
#include "jackseen.h"                           /* JACK_HOT */

#define printf(...) ((void)0)                    /* what it tells about itself: the viewer is on that wire */

/* Its files are packed into the flash (data.h): these find them there */
struct lean_file { const u8 *data; int size, at; };
lean_file *lean_open(const char *name, const char *mode);
int lean_read(void *to, int size, int n, lean_file *f);
#undef FILE
#undef SEEK_SET
#undef SEEK_END
#define FILE lean_file
#define fopen lean_open
#define fread lean_read
#define fseek(f, o, whence) ((f)->at = (whence) ? (f)->size : 0)
#define ftell(f) ((f)->at)
#define fclose(f) ((void)(f))
#define SEEK_SET 0
#define SEEK_END 1
void lean_free(void *p);                        /* what lies in the flash stays */
#define free lean_free

/* Only "NAME{:02d}" */
namespace std { inline string format(const char *f, int n) { string s(f); const char d[3] = { (char)('0' + n / 10), (char)('0' + n % 10), 0 }; const size_t at = s.find("{:02d}"); return at == string::npos ? s : s.replace(at, 6, d); } }

/* The game's screens hold no pixels, only which picture was put there: lean_screen.cpp */
char *jack_screen(void);
void jack_blank(void *screen);
struct lean_layer { void fill(int); };          /* the texts' layer: they are noted by jacklines.cpp */
