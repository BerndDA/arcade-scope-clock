/*
 * The lines to the circle generator and the SID board rest while the power
 * board is off and the Pico runs from USB. Else the 11 picture lines feed the
 * 74HCT541s on the controller through their inputs, these the +5 V the SID
 * board hangs on, and its amplifier plays the picture (2027-01-01, #29).
 *
 * The Pico can't measure the +5 V. It asks the SIDKick, which has the same:
 * its own firmware pulls its A8 up, which the wire back brings to GP1. Our
 * SNES firmware and the updater have no pull-up, but drive it high when they
 * see PHI2. Without USB (VBUS) the Pico's power comes from the power board:
 * then the lines are on, whatever GP1 says.
 *
 * Only the pads are switched off: beam and sound run on, and the viewer shows
 * them. Once on, the lines stay on until "@sidpower" looks again. Only with
 * the SIDKick in the SID board's socket; else they are always on.
 */
#pragma once

#include <stdbool.h>

#ifdef SID_KICK_SOCKET
void lines_look(void);              /* first of all, before beam_start and sid_bus_init use the pins */
void lines_start(void);             /* after them */
void lines_usb(bool wifi);          /* after timesync_init (whether the chip runs): it has VBUS */
void lines_poll(void);              /* every frame */
void lines_command(const char *s);  /* "@sidpower": "" looks again, "on": on, whatever GP1 says */
#else
#include <stdio.h>
static inline void lines_look(void) {}
static inline void lines_start(void) {}
static inline void lines_usb(bool wifi) { (void)wifi; }
static inline void lines_poll(void) {}
static inline void lines_command(const char *s) { (void)s; printf("sidpower: only with a SIDKick in the SID board's socket (make flash SID=SIDKICK)\n"); }
#endif
