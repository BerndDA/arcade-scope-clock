// Super Mario Kart for the browser (kart.html), as on the clock's Pico (firmware/kart): our SNES (firmware/common/snes),
// the strokes and the SID's writes, as WebAssembly. No game data: the page gives it the user's ROM, from which the
// twenty tracks are traced here, too (firmware/kart/tools/tracks.c does it for the Pico). GPL-3.0 with bsnes' DSP-1.
#include <string.h>

#include "beam.h"
#include "console.h"
#include "game.h"
#include "ipl.h"
#include "picture.h"
#include "scene.h"
#include "settings.h"
#include "sound.h"
#define kart_tracks kart_tracks_const   // here they are written
#include "tracks.h"
#undef kart_tracks

#define EXPORT __attribute__((used, visibility("default")))
#define KINDS 0x1EC2F                   // the game's own table: which tiles a track has

struct smk_track kart_tracks[KART_TRACKS];
struct settings settings;
float kart_gain[2] = {1.0f, 1.0f};
static struct scope_dl dl;
struct scope_dl *beam_frame_begin(void) { return &dl; }
static uint8_t _Alignas(4) rom[0x80000 + 4], ram[0x20000 + 4], vram[0x10000 + 4], aram[0x10000 + 4];
static struct console con;
static struct { uint32_t us, regval; } sid[1024];
static int sid_n;

static void to_sid(uint32_t us, uint8_t reg, uint8_t val)
{
	if (sid_n == sizeof sid / sizeof sid[0]) return;
	sid[sid_n].us = us;
	sid[sid_n++].regval = (uint32_t)reg << 8 | val;
}
static void reset(void)
{
	con.rom = rom; con.ram = ram; con.vram = vram; con.aram = aram;
	con_reset(&con, con_own_ipl);
}

EXPORT uint8_t *rom_buf(void) { return rom; }
EXPORT int rom_size(void) { return 0x80000; }
EXPORT int tracks(void) { return KART_TRACKS; }
// Traces track k: its race is started with the keys of the tests and that number in the game's memory. 0: failed
EXPORT int trace(int k)
{
	int since = 0;
	uint16_t color[256];
	con_dsp = NULL;
	reset();
	for (int i = 1; i < 2500 && since < 200; i++) {
		con_frame(&con, i < 1560 ? keys(i) : 0);
		if (i >= 1240 && ram[0x36] != 2) { ram[0x124] = (uint8_t)k; ram[0x126] = rom[KINDS + k]; }
		if (ram[0x36] == 2) since++;
	}
	if (since < 200 || ram[0x124] != k) return 0;
	memset(&kart_tracks[k], 0, sizeof kart_tracks[k]);
	memcpy(color, con.cg, sizeof color);
	const bool ok = smk_trace(&kart_tracks[k], ram + 0x10000, ram + 0xB00, (const uint16_t *)(const void *)vram, color);
	smk_map_by_hand(&kart_tracks[k], k);
	return ok;
}
EXPORT const void *track_data(void) { return kart_tracks; }
EXPORT int track_bytes(void) { return sizeof kart_tracks; }

EXPORT uint8_t *sram_buf(void) { return con.sram; }   // write to it after power_on()
EXPORT void power_on(void) { reset(); sound_start(&con, to_sid); }
// A frame (1/60.0988 s) with these buttons (B, Y, Select, Start, up, down, left, right, A, X, L, R from bit 15 down); its
// sound begins at us. play 0: silent
EXPORT void frame(int pad, uint32_t us, int play)
{
	sid_n = 0;
	sound_frame(&con, us, play);
	con_frame(&con, scene_waits() ? 0 : (uint16_t)pad);
	sound_end(&con);
	scene_frame(&con);
}
// The SID was reset: it is written to anew the next time
EXPORT void frame_hush(void) { sound_frame(&con, 0, 0); }
EXPORT int sid_count(void) { return sid_n; }
EXPORT const void *sid_writes(void) { return sid; }                 // uint32 pairs: due (us), register << 8 | value
EXPORT int screen(void) { return ram[0x36]; }
EXPORT int race(void) { return scene_race(); }

// For DisplayList.run(): dl_round(0) is the oscilloscope, whose 10 x 8 cm the race fills
EXPORT void dl_begin(float ox, float oy, float bright) { (void)ox; (void)oy; (void)bright; }
EXPORT void dl_round(float r) { settings.round = r > 0.0f; picture_wide = !settings.round; }
EXPORT void dl_gain(float gx, float gy) { kart_gain[0] = gx; kart_gain[1] = gy; }
EXPORT void draw(void) { picture_frame(&con); }
EXPORT int dl_count(void) { return dl.n; }
EXPORT const struct scope_orbit *dl_items(void) { return dl.items; }
EXPORT int dl_item_size(void) { return sizeof(struct scope_orbit); }
