/* The picture over USB, for the clock's viewer on the Mac (simulator/pico.html): usbview.c. GPL-2.0-or-later */
#pragma once

#include <stdbool.h>
#include <stdint.h>

struct scope_dl;

bool usbview_key(int c);                        /* 0x02 on, 0x03 off: true if it was one of them */
void usbview_frame(const struct scope_dl *dl, bool wide);   /* a list just published; wide: for a scope, not the tube */
void usbview_reuse(const struct scope_dl *dl);  /* a list about to be drawn anew: no longer sent */
bool usbview_busy(void);                        /* the page is on, and there is something to send */
void usbview_idle(uint32_t us);                 /* sends for so long; 0: a packet begun is finished (before a printf) */
void usbview_stats(uint32_t *sent, uint32_t *skipped, uint32_t *cut);

#ifdef USBVIEW_SID                              /* how many writes may wait; not in Doom, which has no RAM left */
/* The SID's writes, too: each with the time it is due, reg above 24 ignored; the page's SID runs at 1 MHz */
void usbview_sid(uint32_t due_us, uint8_t reg, uint8_t val);
void usbview_sid_chip(bool is8580);
uint32_t usbview_sid_lost(void);                /* since the last call */
#endif
#ifdef USBVIEW_SNES                             /* instead: the SNES' sound chip's writes, read from the SID bus' queue */
void usbview_sid_chip(bool is8580);
uint32_t usbview_sid_lost(void);
bool usbview_snes_again(void);                  /* once, after writes were lost and no song loads any more: the page needs the sound RAM again */
#endif
