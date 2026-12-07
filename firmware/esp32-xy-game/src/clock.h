// The clock faces, a copy of firmware/common/scope/clock.c (scope_scene_digital,
// scope_scene_analog). The time comes from clockNow(), which the main program (or
// the host preview) provides. No Arduino code here.
#pragma once
#include "game.h"

struct ClockTime {
  int year, mon, day, wday;   // mon 1..12, day 1..31, wday 0 = Sunday
  int hour, min, sec;
  float frac;                 // fraction of the second, for a smooth second hand
  bool set;                   // false until the time was set: the faces say so
};
ClockTime clockNow();         // provided by main.cpp or the preview
extern bool clockH12;         // the digital face in 12 hours

int daysInMonth(int mon, int year);

class ClockFace : public Scene {
public:
  explicit ClockFace(bool analog) : analog(analog) {}
  void reset(bool) override {}
  void update(float, Input) override {}
  void draw(DisplayList &dl) override;

private:
  bool analog;
};
