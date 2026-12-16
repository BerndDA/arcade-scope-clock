// GIANA SISTERS for the simulator: the C64 emulator as a whole machine, the game's start from a disk image
// and its picture (firmware/common/giana, VICE's scopegame.c) as WebAssembly. A module of its own, as it
// has the C64's memory and scopegame.c's licence. No game data: the page gives it the user's disk image.
#include <string.h>
#include "giana_boot.h"
#include "giana_game.h"

#define EXPORT __attribute__((used, visibility("default")))

static struct scope_dl dl;
static uint8_t disk[206114];
static _Alignas(8) uint8_t state[GIANA_STATE_SIZE];
static struct { uint32_t cycle, regval; } sid[2048];   // a frame's SID writes
static int sid_n;

void sid_out(uint8_t reg, uint8_t val, uint32_t cycle)
{
	if (sid_n == sizeof sid / sizeof sid[0]) return;
	sid[sid_n].cycle = cycle;
	sid[sid_n++].regval = (uint32_t)reg << 8 | val;
}

// The display list, as in scope-glue.c: DisplayList.run() works with either
EXPORT void dl_begin(float ox, float oy, float bright) { scope_dl_begin(&dl, ox, oy); dl.bright = bright; }
EXPORT void dl_round(float r) { scope_dl_round(&dl, r); }
EXPORT void dl_gain(float gx, float gy) { scope_dl_gain(&dl, gx, gy); }
EXPORT int dl_count(void) { return dl.n; }
EXPORT const struct scope_orbit *dl_items(void) { return dl.items; }
EXPORT int dl_item_size(void) { return sizeof(struct scope_orbit); }

EXPORT uint8_t *disk_buf(void) { return disk; }
EXPORT int disk_max(void) { return sizeof disk; }
EXPORT int boot(int len) { return giana_boot(disk, (size_t)len, state); }   // enum giana_boot_result
EXPORT int start(int go) { sid_n = 0; return giana_game_start((const struct c64_state *)state, go); }   // the title; go: straight on to stage 1
// A frame (20 ms); 0: the C64 has stopped
EXPORT int play(int left, int right, int down, int jump, int fire) { sid_n = 0; return giana_game_play(left, right, down, jump, fire); }
EXPORT int demo(uint32_t random) { sid_n = 0; return giana_game_demo(random); }
EXPORT int demo_over(void) { return giana_game_demo_over(); }
EXPORT int idle(void) { return giana_game_idle(); }
EXPORT void scene(int as_demo) { giana_game_draw(&dl, as_demo, "PRESS SPACE"); }
EXPORT int sid_count(void) { return sid_n; }
EXPORT const void *sid_writes(void) { return sid; }                 // uint32 pairs: cycle in the frame, register << 8 | value
EXPORT const uint8_t *sid_state(void) { return c64_sid_regs(); }    // the registers as they are now
