// Display list for the XY output: lines, arcs and text become strokes of
// evenly spaced points (so every part of the picture gets the same brightness),
// ordered so the beam jumps as little as possible between strokes.
// Coordinates: -1..1 on both axes, like the simulator.
#pragma once
#include <stdint.h>

struct GlyphOp { char t; float a, b, c, d; uint8_t mask; };
struct Glyph { char ch; float w; uint8_t n; const GlyphOp *ops; };

// One packed point: X DAC code in the high byte, Y in the low byte.
typedef uint16_t XYPoint;

class DisplayList {
public:
  void begin();
  void line(float x1, float y1, float x2, float y2);
  void ellipse(float cx, float cy, float rx, float ry, uint8_t mask = 0xFF);
  void circle(float cx, float cy, float r, uint8_t mask = 0xFF) { ellipse(cx, cy, r, r, mask); }
  void text(const char *s, float x, float y, float h);
  // Orders the strokes into out[] and returns the number of points.
  int finish(XYPoint *out, int max);
  static const int MAX_OUT = 14000;

  float step = 0.012f;   // point spacing (about 1.5 DAC steps)
  int dwell = 2;         // extra points at the ends of each stroke, sharpens corners

private:
  static const int MAX_PTS = 12000, MAX_STROKES = 600;
  static_assert(MAX_PTS < 65536, "stroke offsets are 16 bit");
  struct Stroke { uint16_t start, len; };
  XYPoint pts[MAX_PTS];
  Stroke strokes[MAX_STROKES];
  int npts = 0, nstrokes = 0;
  bool open = false;
  void strokeBegin();
  void point(float x, float y);
  void strokeEnd();
};
