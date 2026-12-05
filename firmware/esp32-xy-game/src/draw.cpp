#include "draw.h"
#include "font.h"
#include <math.h>
#include <string.h>

static const float TAU = 6.2831853f, OCT = TAU / 8;

static inline XYPoint pack(float x, float y) {
  // -1..1 to DAC codes 8..248, a small margin from the rails where the DAC is least linear
  int ix = (int)lroundf(128 + x * 120), iy = (int)lroundf(128 + y * 120);
  return (XYPoint)(ix << 8 | iy);
}

void DisplayList::begin() { npts = nstrokes = 0; open = false; }

void DisplayList::strokeBegin() {
  if (nstrokes >= MAX_STROKES) return;
  strokes[nstrokes].start = npts; strokes[nstrokes].len = 0;
  open = true;
}

void DisplayList::point(float x, float y) {
  if (!open || npts >= MAX_PTS) return;
  if (x < -1 || x > 1 || y < -1 || y > 1) {   // off screen: split the stroke here
    strokeEnd(); strokeBegin(); return;
  }
  pts[npts++] = pack(x, y);
  strokes[nstrokes].len++;
}

void DisplayList::strokeEnd() {
  if (!open) return;
  open = false;
  if (strokes[nstrokes].len) nstrokes++;
}

void DisplayList::line(float x1, float y1, float x2, float y2) {
  int n = (int)ceilf(hypotf(x2 - x1, y2 - y1) / step);
  if (n < 1) n = 1;
  strokeBegin();
  for (int i = 0; i <= n; i++) point(x1 + (x2 - x1) * i / n, y1 + (y2 - y1) * i / n);
  strokeEnd();
}

// Octant 0 starts at the leftmost point and runs clockwise over the top, as on
// the clock (the beam sits at (-cos φ, sin φ)). 0x0F is the top half.
void DisplayList::ellipse(float cx, float cy, float rx, float ry, uint8_t mask) {
  if (!mask) return;
  // Start at an unlit octant so every lit run is one stroke.
  int first = 0;
  if (mask != 0xFF) while (mask >> first & 1) first++;
  float per = 3.1415927f * (3 * (rx + ry) - sqrtf((3 * rx + ry) * (rx + 3 * ry)));
  int perOct = (int)ceilf(per / 8 / step);
  if (perOct < 2) perOct = 2;
  bool lit = false;
  for (int k = 0; k < 8; k++) {
    int o = (first + k) & 7;
    bool on = mask >> o & 1;
    if (on && !lit) { strokeBegin(); float p = o * OCT; point(cx - rx * cosf(p), cy + ry * sinf(p)); }
    if (!on && lit) strokeEnd();
    lit = on;
    if (on) for (int i = 1; i <= perOct; i++) {
      float p = (o + (float)i / perOct) * OCT;
      point(cx - rx * cosf(p), cy + ry * sinf(p));
    }
  }
  if (lit) strokeEnd();
}

static const Glyph *glyphOf(char ch) {
  for (int pass = 0; pass < 2; pass++) {
    for (const Glyph &g : FONT) if (g.ch == ch) return &g;
    if (ch >= 'a' && ch <= 'z') ch -= 32; else break;   // missing lowercase falls back to capitals
  }
  return nullptr;
}

void DisplayList::text(const char *s, float x, float y, float h) {
  float sc = h / 2, w = 0;
  for (const char *c = s; *c; c++) { const Glyph *g = glyphOf(*c); w += (g ? g->w : 1) + .5f; }
  w -= .5f;
  float gx = x - w * sc / 2, gy = y - h / 2;
  for (const char *c = s; *c; c++) {
    const Glyph *g = glyphOf(*c);
    if (!g) { gx += 1.5f * sc; continue; }
    for (int i = 0; i < g->n; i++) {
      const GlyphOp &p = g->ops[i];
      if (p.t == 'L') line(gx + p.a * sc, gy + p.b * sc, gx + p.c * sc, gy + p.d * sc);
      else ellipse(gx + p.a * sc, gy + p.b * sc, p.c * sc, p.d * sc, p.mask);
    }
    gx += (g->w + .5f) * sc;
  }
}

int DisplayList::finish(BeamPoint *out, int max) {
  strokeEnd();
  static bool used[MAX_STROKES];
  memset(used, 0, sizeof used);
  int n = 0, bx = 128, by = 128;
  auto dist = [&](XYPoint p) { int dx = (p >> 8) - bx, dy = (p & 255) - by; return dx * dx + dy * dy; };
  for (int done = 0; done < nstrokes; done++) {
    // Greedy: the nearest stroke end to where the beam is now.
    int best = -1, bd = 1 << 30; bool rev = false;
    for (int i = 0; i < nstrokes; i++) {
      if (used[i]) continue;
      const Stroke &s = strokes[i];
      int da = dist(pts[s.start]), db = dist(pts[s.start + s.len - 1]);
      if (da < bd) { bd = da; best = i; rev = false; }
      if (db < bd) { bd = db; best = i; rev = true; }
    }
    used[best] = true;
    const Stroke &s = strokes[best];
    if (n + s.len + 2 * dwell + settle > max) break;
    // Blank the jump and let the DAC settle at the stroke start. A jump of a
    // DAC step or two (strokes that touch) stays lit.
    XYPoint first = pts[rev ? s.start + s.len - 1 : s.start];
    if (settle && (done == 0 || bd > 8)) for (int k = 0; k < settle; k++) out[n++] = first | BEAM_DARK;
    for (int j = 0; j < s.len; j++) {
      XYPoint p = pts[rev ? s.start + s.len - 1 - j : s.start + j];
      int rep = (j == 0 || j == s.len - 1) ? 1 + dwell : 1;
      while (rep--) out[n++] = p;
      bx = p >> 8; by = p & 255;
    }
  }
  return n;
}
