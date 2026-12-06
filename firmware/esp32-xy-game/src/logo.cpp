// The case logo for the beam: a split ring (the C of clock) with an upright sine
// in it (the S of scope), "arcade" letter-spaced above "scope clock".
// Numbers in the logo's own units, as in logo_2d (100 high, 343 wide, centred):
// the ring's outline and the sine are one stroke each, the letters come from
// the vector font, each at the centre of the case font's letter.
#include "logo.h"
#include <math.h>

static const float K = 1.9f / 343;            // logo units to screen: the full width
static inline float X(float u) { return (u - .5f) * K; }
static inline float Y(float v) { return v * K; }

struct Letter { char c; float x; };
static const Letter ARCADE[] = { {'a', -85.5f}, {'r', -62}, {'c', -43.6f}, {'a', -19.2f}, {'d', 5.4f}, {'e', 31.2f} };
static const Letter SCOPE[] = { {'s', -82.5f}, {'c', -56.1f}, {'o', -28.2f}, {'p', 1}, {'e', 28.6f},
                                {'c', 67.8f}, {'l', 86.8f}, {'o', 107.1f}, {'c', 134.9f}, {'k', 161.2f} };

static void letters(DisplayList &d, const Letter *l, int n, float baseline, float h) {
  char s[2] = { 0, 0 };
  for (int i = 0; i < n; i++) { s[0] = l[i].c; d.text(s, X(l[i].x), Y(baseline + h / 2), h * K); }
}

void drawLogo(DisplayList &d) {
  const float CX = -123, R = 48, RI = 26, CUT = 6;   // ring centre, outer and inner radius, cut at CX + CUT
  static float ring[2 * 112], sine[2 * 61];
  static bool made = false;
  if (!made) {
    made = true;
    // Outline: outer arc round the left from the top of the cut to its bottom,
    // up the cut, inner arc back, and closed at the top of the cut
    float a0 = atan2f(sqrtf(R * R - CUT * CUT), CUT), b0 = atan2f(sqrtf(RI * RI - CUT * CUT), CUT);
    int n = 0;
    for (int i = 0; i <= 64; i++) { float a = a0 + (6.2831853f - 2 * a0) * i / 64; ring[n++] = X(CX + R * cosf(a)); ring[n++] = Y(R * sinf(a)); }
    for (int i = 0; i <= 44; i++) { float a = 6.2831853f - b0 - (6.2831853f - 2 * b0) * i / 44; ring[n++] = X(CX + RI * cosf(a)); ring[n++] = Y(RI * sinf(a)); }
    ring[n++] = ring[0]; ring[n++] = ring[1];
    // The sine, 1.24 periods from top to bottom
    for (int i = 0; i <= 60; i++) {
      float u = -.12f + 1.24f * i / 60;
      sine[2 * i] = X(CX - 2 - 12 * sinf(6.2831853f * u)); sine[2 * i + 1] = Y(20 - 40.0f * i / 60);
    }
  }
  d.path(ring, 111);
  d.path(sine, 61);
  letters(d, ARCADE, 6, 9.7f, 24);   // baseline, height (x-height 0.6 of it, as the case font's)
  letters(d, SCOPE, 10, -36.6f, 44);
}
