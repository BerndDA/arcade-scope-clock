#include "orbits.h"
#include "scene.h"
#include <stdlib.h>

void (*sceneSfx)(int e) = nullptr;

struct scope_dl *scopeList() {
  static struct scope_dl *s = (struct scope_dl *)calloc(1, sizeof(struct scope_dl));
  return s;
}

// The codes back to screen units (dlist.c makes them)
static inline float sizeOf(uint16_t c) { return c / 65535.0f * SCOPE_SIZE_FULL; }
static inline float posOf(uint16_t c) { return c / 4095.0f * 2 - 1; }

void drawOrbits(DisplayList &d, const struct scope_dl &s, int first) {
  for (int i = first; i < s.n; i++) {
    const struct scope_orbit &o = s.items[i];
    float cx = posOf(o.px), cy = posOf(o.py), rx = sizeOf(o.sx), ry = sizeOf(o.sy);
    switch (o.mux) {
      case SCOPE_MUX_COS: d.ellipse(cx, cy, rx, ry, o.mask); break;    // X sine, Y cosine
      case SCOPE_MUX_SIN: d.line(cx - rx, cy - ry, cx + rx, cy + ry); break;   // rising
      case SCOPE_MUX_NSIN: d.line(cx - rx, cy + ry, cx + rx, cy - ry); break;  // falling
      default: d.line(cx - rx, cy, cx + rx, cy); break;                  // Y at 0: level
    }
  }
}
