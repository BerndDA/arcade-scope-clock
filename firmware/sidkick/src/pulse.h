/* The RGB LED while the updater runs, without hardware: blue, breathing, while it waits; orange, a heart's two beats each
 * second, while a firmware is replaced: don't switch off; green when it is whole; red, on and off, when something failed.
 * From one to the other it fades. Never more than three flashes a second, never brighter than PULSE_MOST */
#pragma once
#include <stdint.h>

enum pulse { PULSE_WAITS, PULSE_WRITES, PULSE_DONE, PULSE_FAILED };
enum { PULSE_HZ = 100, PULSE_MOST = 40, PULSE_GREEN_MS = 700 };     /* so long green before the chip starts anew */
struct pulse_led { uint32_t was, at; int32_t c[3]; };   /* zero: dark */
/* PULSE_HZ times a second: 0xRRGGBB */
uint32_t pulse_next(struct pulse_led *l, enum pulse p);
