/*
 * New firmware for the SIDKick from the server in the settings (tools/serve.py: sidkick.txt, sidkick/<crc32>), without
 * the Mac's bus.py: SIDKICK in the menu's SETTINGS, "@sidkick server". Only ours, never the SIDKick's own, which is the
 * way out if this breaks off. sidkick.c has the bus and the updater's answers; here is what bus.py decides otherwise:
 *
 * The file comes twice, by a ring, for it may be larger than the RAM that is free. First only its sectors' checksums
 * are noted and all of it is checked, while the SIDKick is still the SID. Then the updater says its own, and only what
 * differs is written, out of the second time, the first sector last. Nothing is opened before the whole file has been here.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* As sidkick_enter; ram: n bytes, until sidkick_leave. False: it can't, and says why */
bool sidkick_server_enter(uint8_t *ram, size_t n);
void sidkick_server_poll(void);         /* by sidkick_poll */
