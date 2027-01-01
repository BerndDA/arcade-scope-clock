/* A USB stick on the SIDKick's own USB, its files for the clock (../../../common/snes/sfile.h), beside the sound of the SNES:
 * all of it on core 0, which only has the bus' interrupt and the LED besides. It writes only for SFILE_WRITE,
 * into files of the clock's own folder */
#pragma once
#include <stdbool.h>
#include <stdint.h>

/* beside: called again and again while a file is read, which takes seconds */
void stick_start(void (*beside)(void));
/* Each write of the bus, from who takes them (core 1): is it a request? */
void stick_hears(uint8_t adr, uint8_t val);
/* Again and again. Returns only when a whole file is read */
void stick_run(void);
/* The wire back is the file's, or was a moment ago: nothing else may be sent */
bool stick_has_wire(void);
/* The LED's colour, for 2 s after a request; else false, and it is the music's:
 *   blue             no stick
 *   violet           something is plugged in, but hasn't said what it is. If it stays: D+ and D- swapped, or a bad contact
 *   green, yellow    a stick it can read; a file is on its way
 *   red, flashing    2 the stick doesn't answer, 3 no FAT (enum sfile_result) */
bool stick_colour(uint32_t *rgb);
