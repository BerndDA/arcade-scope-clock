// The clock faces: scope_scene_digital and scope_scene_analog from
// firmware/common/scope/clock.c, the clock's and the simulator's faces.
#include "clock.h"

bool clockH12 = false;

int daysInMonth(int mon, int year) {
  static const uint8_t D[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
  bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
  return mon == 2 && leap ? 29 : D[(mon - 1) % 12];
}

void ClockFace::draw(DisplayList &dl) {
  ClockTime c = clockNow();
  struct scope_time t = { c.year, c.mon, c.day, c.wday, c.hour, c.min, c.sec, c.frac, c.set };
  struct scope_dl *s = scopeList();
  scope_dl_begin(s, 0, 0);
  if (analog) scope_scene_analog(s, &t); else scope_scene_digital(s, &t, clockH12);
  drawOrbits(dl, *s);
}
