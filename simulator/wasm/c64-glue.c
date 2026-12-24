// The shared C64 emulator (firmware/common/c64/c64.c) and the clock's sound
// driver (firmware/common/sound/sid_driver.c) as WebAssembly for the
// simulator. JS copies a .sid file into file_buf(), calls load(), then play()
// once per period; the emulator calls the imported sid_out() for every SID
// write (with its cycle) and sid_in() for every read. The driver's writes come
// out through the imported drv_write().
#include <string.h>
#include "c64.h"
#include "sid_driver.h"

#define EXPORT __attribute__((used, visibility("default")))

static uint8_t file[0x10000 + 0x7e];
static struct sid_tune tune;

EXPORT uint8_t *file_buf(void) { return file; }
EXPORT int file_max(void) { return sizeof file; }

// Returns 0, 1 if init didn't return (the tune may still play), or a
// negative sid_parse() error.
EXPORT int load(int len, int song)
{
	int e = sid_parse(file, len, len, &tune);
	if (e) return e;
	uint8_t *ram = c64_reset();
	memcpy(ram + tune.load, file + tune.data_offset, tune.data_len);
	return c64_start(&tune, song) ? 1 : 0;
}

EXPORT int play(void) { return c64_play(); }
EXPORT uint32_t period(void) { return c64_period_cycles(); }
EXPORT uint32_t clock_hz(void) { return c64_clock_hz(); }
EXPORT int pc(void) { return c64_pc(); }
EXPORT const char *mode(void) { return c64_mode_name(); }
EXPORT const char *strerror_sid(int e) { return sid_strerror(e); }

// The sound driver
extern void drv_write(uint8_t reg, uint8_t val);
EXPORT void drv_init(void) { sd_init(drv_write); }
EXPORT void drv_clear(void) { sd_clear(); }
EXPORT void drv_chip(int is8580) { sd_chip(is8580); }
EXPORT int drv_sfx(int e) { return sd_sfx(e); }
EXPORT int drv_sfx_count(void) { return SD_SFX_COUNT; }
EXPORT const char *drv_sfx_name(int e) { return sd_sfx_name(e); }
EXPORT int drv_chime(int kind, int hour) { return sd_chime(kind, hour); }
EXPORT int drv_demo(void) { return sd_demo(); }
EXPORT int drv_music(int tune) { return sd_music(tune); }
EXPORT void drv_stop_music(void) { sd_stop_music(); }
EXPORT void drv_tick(void) { sd_tick(); }
EXPORT int drv_tracks(void) { return sd_tracks(); }
EXPORT int drv_voices(void) { return sd_voices(); }
