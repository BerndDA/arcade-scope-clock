/* The picture over USB, for the clock's viewer on the Mac (simulator/pico.html): usbview.c. GPL-2.0-or-later */
#pragma once

#include <stdbool.h>
#include <stdint.h>

struct scope_dl;

bool usbview_key(int c);                        /* 0x02 on, 0x03 off: true if it was one of them */
void usbview_frame(const struct scope_dl *dl, bool wide);   /* a list just published; wide: for a scope, not the tube */
void usbview_reuse(const struct scope_dl *dl);  /* a list about to be drawn anew: no longer sent */
void usbview_idle(uint32_t us);                 /* sends for so long; 0: a packet begun is finished (before a printf) */
void usbview_stats(uint32_t *sent, uint32_t *skipped, uint32_t *cut);
