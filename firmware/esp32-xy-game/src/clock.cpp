// A copy of firmware/common/scope/clock.c (the simulator's and the controller's faces). Keep the two in step
// until this firmware draws with firmware/common/scope.
#include "clock.h"
#include <math.h>
#include <stdio.h>

static const float TAU = 6.2831853f;
static const char *const WEEKDAYS[] = { "SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT" };
bool clockH12 = false;

int daysInMonth(int mon, int year) {
  static const uint8_t D[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
  bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
  return mon == 2 && leap ? 29 : D[(mon - 1) % 12];
}

static void digital(DisplayList &dl, const ClockTime &t) {
  int h = t.hour;
  if (clockH12) { h %= 12; if (h == 0) h = 12; }
  char s[32];
  snprintf(s, sizeof s, "%02d:%02d:%02d", h, t.min, t.sec);
  dl.text(s, 0, .1f, .36f);
  if (t.set) {
    snprintf(s, sizeof s, "%s %02d.%02d.%d", WEEKDAYS[t.wday % 7], t.day, t.mon, t.year);
    dl.text(s, 0, -.42f, .12f);
  } else dl.text("SET THE TIME IN THE MENU", 0, -.42f, .08f);
  for (int i = 0; i < 12; i++) {
    float a = i / 12.0f * TAU;
    dl.circle(sinf(a) * .92f, cosf(a) * .92f, .008f);
  }
  float a = (t.sec + t.frac) / 60 * TAU;
  dl.circle(sinf(a) * .92f, cosf(a) * .92f, .022f);
}

// A hand: a line, or for wide hands a diamond (the circle generator can't
// rotate an ellipse, so the simulator draws them this way too)
static void hand(DisplayList &dl, float a, float len, float width, float tail) {
  float sx = sinf(a), sy = cosf(a);
  if (width <= 0) { dl.line(-sx * tail, -sy * tail, sx * len, sy * len); return; }
  float mx = sx * len * .3f, my = sy * len * .3f, nx = -sy * width, ny = sx * width;
  float xy[] = { 0, 0, mx + nx, my + ny, sx * len, sy * len, mx - nx, my - ny, 0, 0 };
  dl.path(xy, 5);
}

static void analog(DisplayList &dl, const ClockTime &t) {
  float s = t.sec + t.frac, m = t.min + s / 60, h = t.hour % 12 + m / 60;
  dl.circle(0, 0, .95f);
  for (int i = 0; i < 12; i++) {
    float a = i / 12.0f * TAU, r0 = i % 3 == 0 ? .74f : .83f;
    dl.line(sinf(a) * r0, cosf(a) * r0, sinf(a) * .9f, cosf(a) * .9f);
  }
  dl.text("12", 0, .6f, .13f); dl.text("3", .6f, 0, .13f); dl.text("6", 0, -.6f, .13f); dl.text("9", -.6f, 0, .13f);
  if (t.set) {
    char d[12];
    snprintf(d, sizeof d, "%s %02d", WEEKDAYS[t.wday % 7], t.day);
    dl.text(d, .34f, 0, .07f);
  } else dl.text("SET TIME", 0, -.3f, .07f);
  hand(dl, h / 12 * TAU, .46f, .04f, 0);
  hand(dl, m / 60 * TAU, .72f, .025f, 0);
  hand(dl, s / 60 * TAU, .84f, 0, .14f);
  dl.circle(0, 0, .03f);
}

void ClockFace::draw(DisplayList &dl) {
  ClockTime t = clockNow();
  if (analog) ::analog(dl, t); else digital(dl, t);
}
