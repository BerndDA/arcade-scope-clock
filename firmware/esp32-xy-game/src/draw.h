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
// A point of the finished frame: XYPoint, plus BEAM_DARK while the beam jumps,
// and above that how many point times the beam stays there (settle points,
// stroke ends and dots are one entry each, not one per point).
typedef uint32_t BeamPoint;
static const BeamPoint BEAM_DARK = 1u << 16;
static const int BEAM_COUNT_SHIFT = 17;
static inline int beamCount(BeamPoint b) { return (int)(b >> BEAM_COUNT_SHIFT); }

class DisplayList {
public:
  void begin();
  void line(float x1, float y1, float x2, float y2);
  void ellipse(float cx, float cy, float rx, float ry, uint8_t mask = 0xFF);
  void circle(float cx, float cy, float r, uint8_t mask = 0xFF) { ellipse(cx, cy, r, r, mask); }
  void text(const char *s, float x, float y, float h);   // centred on x, y
  float textWidth(const char *s, float h) const;
  // A polyline through n points (xy: x0, y0, x1, y1, ...) as one stroke
  void path(const float *xy, int n);
  // The beam held on one point for n points' time (a bright dot)
  void dot(float x, float y, int n);
  // Orders the strokes into out[] and returns the number of entries;
  // points says how many point times they take.
  int finish(BeamPoint *out, int max);
  static const int MAX_OUT = 6000;   // entries: a game frame is about 1000, the menu 4000
  int points = 0;

  float step = 0.012f;   // point spacing (about 1.5 DAC steps)
  int dwell = 2;         // extra points at the ends of each stroke, sharpens corners
  int settle = 0;        // dark points at the start of a stroke after a jump (Z blanking)
  int settleStep = 24;   // plus one per this many DAC steps of jump: the DACs and the scope lag
  bool greedy = false;   // false: strokes in drawing order, the same every frame (no jumping)

private:
  static const int MAX_PTS = 6000, MAX_STROKES = 600;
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
