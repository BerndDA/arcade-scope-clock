/* The SID from the bus' writes, each at its cycle (sidchip.h), and what the clock says to the SIDKick's own firmware
 * besides (../../controller/src/sound/sid_bus.c): the same commands, so that it needn't know which of the two it has.
 * No hardware here (test/sidplay.c)
 *
 *   $FF to $1F         the config mode: then $1E says which byte, 224 + n up to 31, else 64 n; $1D writes it and goes on to the next.
 *                      0: the model (0: 6581), 3: the volume (0-14), 51: the LED (0: dark). $FE to $1D applies them, any other write
 *                      to $1F but $FB ends it; also 25 ms
 *   $FC to $1F         samples: $18 is one, 8 bits, held until the next. $F9: the SID again, from the beginning; $FA: as it was
 *   $A0 | 0 to 14      to $1F: the volume (slink.h)
 *   SNES               to $19-$1C: that is wanted; UPDT, OWNS: the updater, the SIDKick's own firmware: the chip anew, the loader
 *                      hears the rest of it */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "bus.h"

#define SIDPLAY_RATE 44100
#define SIDPLAY_LAG 400         /* us: so late is a write heard, and the DAC's lead */
#define SIDPLAY_STEP 5          /* cycles at once; up to 8 to catch up */
#define SIDPLAY_GONE 20000      /* so far behind: not to be caught up, go on from now */

enum sidplay_event { SIDPLAY_NONE, SIDPLAY_TO_SNES, SIDPLAY_ANEW };
struct sidplay {
	bool (*take)(struct bus_write *w);
	void (*put)(uint32_t at, int16_t left, int16_t right);
	struct bus_write next;
	bool have, is8580, config, samples;
	uint8_t at;                 /* the config byte */
	const char *says;           /* the word that is being said */
	uint8_t new_type;
	uint32_t config_us, word;
	int16_t held;
	uint32_t cycle, made;       /* as far as it is, us; the sample's number */
	uint64_t due, each;         /* the next sample, us << 32; from one to the next */
	int32_t gain;               /* on its way to the volume */
	volatile uint8_t volume;    /* 0-14 */
	volatile bool dark;
	volatile uint32_t late;     /* times the DAC was faster, or it was too far behind */
	volatile int32_t peak;
};
/* hz256: the samples a second, by 256, as the DAC makes them; now, played: as for sidplay_run */
void sidplay_start(struct sidplay *s, uint32_t now, uint32_t played, uint32_t hz256);
/* Again and again. False: nothing to do yet */
bool sidplay_run(struct sidplay *s, uint32_t now, uint32_t played, enum sidplay_event *event);
