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

// Moves a shape onto the DAC grid. A shape that moves by fractions of a step
// would round differently every frame and change its outline (it wobbles);
// on the grid it keeps exactly the same points and moves in whole steps.
static inline float snap(float v) { return roundf(v * 120) / 120; }

void DisplayList::line(float x1, float y1, float x2, float y2) {
  float dx = snap(x1) - x1, dy = snap(y1) - y1;
  x1 += dx; y1 += dy; x2 += dx; y2 += dy;
  int n = (int)ceilf(hypotf(x2 - x1, y2 - y1) / step);
  if (n < 1) n = 1;
  strokeBegin();
  for (int i = 0; i <= n; i++) point(x1 + (x2 - x1) * i / n, y1 + (y2 - y1) * i / n);
  strokeEnd();
}

void DisplayList::path(const float *xy, int n) {
  if (n < 2) return;
  float dx = snap(xy[0]) - xy[0], dy = snap(xy[1]) - xy[1];   // on the grid, like line()
  strokeBegin();
  point(xy[0] + dx, xy[1] + dy);
  for (int k = 1; k < n; k++) {
    float x1 = xy[2 * k - 2], y1 = xy[2 * k - 1], x2 = xy[2 * k], y2 = xy[2 * k + 1];
    int m = (int)ceilf(hypotf(x2 - x1, y2 - y1) / step);
    if (m < 1) m = 1;
    for (int i = 1; i <= m; i++) point(x1 + (x2 - x1) * i / m + dx, y1 + (y2 - y1) * i / m + dy);
  }
  strokeEnd();
}

void DisplayList::dot(float x, float y, int n) {
  strokeBegin();
  for (int i = 0; i < n; i++) point(x, y);
  strokeEnd();
}

// Octant 0 starts at the leftmost point and runs clockwise over the top, as on
// the clock (the beam sits at (-cos φ, sin φ)). 0x0F is the top half.
void DisplayList::ellipse(float cx, float cy, float rx, float ry, uint8_t mask) {
  if (!mask) return;
  cx = snap(cx); cy = snap(cy);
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

float DisplayList::textWidth(const char *s, float h) const {
  float w = 0;
  for (const char *c = s; *c; c++) { const Glyph *g = glyphOf(*c); w += (g ? g->w : 1) + .5f; }
  return *s ? (w - .5f) * h / 2 : 0;
}

void DisplayList::text(const char *s, float x, float y, float h) {
  float sc = h / 2;
  float gx = x - textWidth(s, h) / 2, gy = y - h / 2;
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
  points = 0;
  // One entry per point, or more point times on one entry when it repeats
  auto emit = [&](BeamPoint p, int count) {
    if (n && (out[n - 1] & 0x1FFFF) == p) out[n - 1] += (BeamPoint)count << BEAM_COUNT_SHIFT;
    else out[n++] = p | (BeamPoint)count << BEAM_COUNT_SHIFT;
    points += count;
  };
  // The pass repeats, so the beam comes to the first stroke from the end of the
  // last one (known up front only in drawing order).
  if (!greedy && nstrokes) { XYPoint e = pts[strokes[nstrokes - 1].start + strokes[nstrokes - 1].len - 1]; bx = e >> 8; by = e & 255; }
  auto dist = [&](XYPoint p) { int dx = (p >> 8) - bx, dy = (p & 255) - by; return dx * dx + dy * dy; };
  for (int done = 0; done < nstrokes; done++) {
    // The next stroke: in drawing order, or (greedy) the one that starts nearest
    // to the beam. Greedy jumps are shorter, but the order changes whenever
    // something moves; since the beam lags after a jump, every shape then lands
    // a little differently each frame and the picture jumps. Strokes are always
    // drawn forwards for the same reason.
    int best = done, bd;
    if (greedy) {
      bd = 1 << 30;
      for (int i = 0; i < nstrokes; i++) {
        if (used[i]) continue;
        int da = dist(pts[strokes[i].start]);
        if (da < bd) { bd = da; best = i; }
      }
      used[best] = true;
    } else bd = dist(pts[strokes[best].start]);
    const Stroke &s = strokes[best];
    // Dark points while the beam travels and settles, more for longer jumps.
    // A jump of a DAC step or two (strokes that touch) gets none.
    int ns = 0;
    if (done == 0 || bd > 8) ns = settle + (int)(sqrtf((float)bd) / settleStep);
    if (n + s.len + 1 > max) break;
    XYPoint first = pts[s.start];
    if (ns) emit(first | BEAM_DARK, ns);
    for (int j = 0; j < s.len; j++) {
      XYPoint p = pts[s.start + j];
      emit(p, (j == 0 || j == s.len - 1) ? 1 + dwell : 1);
      bx = p >> 8; by = p & 255;
    }
  }
  return n;
}
