/* As beam.h: no USB here */
#pragma once
#include <stdbool.h>
struct scope_dl;
static inline void usbview_reuse(const struct scope_dl *dl) { (void)dl; }
static inline void usbview_frame(const struct scope_dl *dl, bool wide) { (void)dl; (void)wide; }
