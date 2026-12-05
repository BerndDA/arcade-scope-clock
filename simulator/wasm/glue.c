// The SID player firmware's C64 emulator (firmware/sid-player/src/c64.c) as
// WebAssembly for the simulator. JS copies a .sid file into file_buf(), calls
// load(), then play() once per period; the emulator calls the imported
// sid_out() for every SID write (with its cycle) and sid_in() for every read.
#include <string.h>
#include "c64.h"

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
