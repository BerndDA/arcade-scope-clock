/*
 * VICE's SID: the C64 emulator on the Mac plays on the clock's SID board, over
 * the USB port of the console (../common/vice: the link; VICE's side is its
 * engine "SID bridge"). The picture isn't part of it: the clock goes on with
 * its own.
 *
 * While a session runs the port's input is VICE's, and what the console
 * prints goes to VICE's log. The session's memory is in the modes' shared
 * RAM (mode.h), so whatever else uses that is off: the modes, SID TUNES, the web radio.
 */
#pragma once

#include <stdbool.h>

/* take: a session starts, the SID and the shared RAM have to be free after it; give: it is over */
void vice_init(void (*take)(void), void (*give)(void));
/* A byte of the console's input, outside a session: true if it belongs to a session's start */
bool vice_byte(int c);
bool vice_active(void);
/* Every frame, and every ms or so while active */
void vice_poll(void);
/* Since the last call, for the log */
const char *vice_stats(void);
