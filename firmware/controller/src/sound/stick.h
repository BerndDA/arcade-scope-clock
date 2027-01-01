/*
 * "@stick [BAUD] NAME": a file from the USB stick on the SIDKick (../../../sidkick, "A USB stick"; the protocol:
 * ../../../common/snes/sfile.h), and how long it took. A trial: the file isn't kept, only its crc32 is said.
 *
 * The SIDKick is called as the SNES' sound chip is, whose firmware reads the stick, too. It stays that for 4 s after a file:
 * the next one begins at once. What comes over the wire
 * the DMA puts into a ring in the modes' shared RAM, so the picture goes on: only from a scene without a mode.
 */
#pragma once

#include <stdbool.h>

bool stick_enter(const char *args);     /* false: it says why */
void stick_poll(void);                  /* every frame */
bool stick_busy(void);
void stick_leave(void);                 /* the SID again; also in the middle */
