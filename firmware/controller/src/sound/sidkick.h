/*
 * "@sidkick": new firmware for the SIDKick over the SID's bus (../../../sidkick, "Updates over the bus"; `make update`
 * there). The clock calls its updater and then only passes on: packets (../../../common/snes/sload.h) from USB to the
 * bus as they come, a byte at a time and without keeping them, the answers from the wire back to USB. What is sent, and
 * whether it came right, the Mac decides (../../../sidkick/tools/bus.py). The clock shows how far it is.
 *
 * From the Mac: SLOAD_BEGIN, then the packet. One is for the clock itself, SIDKICK_SAYS: how many sectors come (2), and
 * what (text); $FFFF sectors: it has failed, and why. To the Mac, among what else the console prints, lines:
 *   sidkick: ready | sidkick: failed, WHY | sidkick> ANSWER in hex | sidkick> none
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define SIDKICK_SAYS 'M'
enum sidkick_phase { SIDKICK_OFF, SIDKICK_CALLS, SIDKICK_READY, SIDKICK_WRITES, SIDKICK_DONE, SIDKICK_FAILED };
struct sidkick_view {
	enum sidkick_phase phase;
	uint16_t done, total;           /* sectors */
	uint8_t whole;                  /* sload_info's */
	char text[24];                  /* what is sent, or why it failed */
};

/* False: this build has no SIDKick with a wire back. Nobody else may have the SID (digi_stop, no mode) */
bool sidkick_enter(void);
void sidkick_leave(void);               /* the SIDKick is the SID again, started anew */
bool sidkick_byte(int c);               /* from USB, in any phase. True: it was the beginning of a packet, all of it is taken */
void sidkick_poll(void);                /* once a frame */
bool sidkick_busy(void);                /* it mustn't be disturbed */
bool sidkick_over(void);                /* it has shown how it ended */
const struct sidkick_view *sidkick_look(void);
