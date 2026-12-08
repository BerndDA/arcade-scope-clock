#include "menu.h"
#include "clock.h"
#include <stdio.h>

const uint8_t Menu::BRIGHT[NUM_BRIGHT] = { 100, 70, 50, 35, 25, 15 };

enum Kind { GAME, SCREEN, BRIGHTNESS, ZBLANK, PERIOD, FINE, HOUR, MINUTE, DAY, MONTH, YEAR, H12, SOUND, CHIMES };
struct Item { const char *label; Kind kind; int arg; };
static const Item ITEMS[] = {
  { "CORE GUARD", GAME, 0 },
  { "BEAM RUNNER", GAME, 1 },
  { "RING DIVER", GAME, 4 },
  { "DIGITAL CLOCK", GAME, 2 },
  { "ANALOG CLOCK", GAME, 3 },
  { "SID TUNES", GAME, 5 },
  { "HOUR", HOUR, 0 },
  { "MINUTE", MINUTE, 0 },
  { "DAY", DAY, 0 },
  { "MONTH", MONTH, 0 },
  { "YEAR", YEAR, 0 },
  { "12 HOURS", H12, 0 },
  { "SOUND", SOUND, 0 },
  { "CHIMES", CHIMES, 0 },
  { "TEST PATTERN", SCREEN, 1 },
  { "DOT TEST", SCREEN, 2 },
  { "LOGO", SCREEN, 3 },
  { "BRIGHTNESS", BRIGHTNESS, 0 },
  { "Z BLANKING", ZBLANK, 0 },
  { "POINT TIME", PERIOD, 0 },
  { "FINE LINES", FINE, 0 },
};
static const int N = sizeof ITEMS / sizeof ITEMS[0];

int Menu::brightStep(int pct) {
  for (int i = NUM_BRIGHT - 1; i > 0; i--) if (BRIGHT[i] >= pct) return i;
  return 0;
}

// Changes the setting of an item by one step; false if nothing changed
static bool change(Kind k, int dir, MenuSettings &s) {
  switch (k) {
    case BRIGHTNESS: {   // right is brighter: towards index 0
      int i = Menu::brightStep(s.bright) - dir;
      if (i < 0 || i >= Menu::NUM_BRIGHT) return false;
      s.bright = Menu::BRIGHT[i]; return true;
    }
    case ZBLANK: s.zMode = (s.zMode + dir + 3) % 3; return true;
    case PERIOD: {
      int q = s.periodQ + dir;
      if (q < Menu::PERIOD_MIN || q > Menu::PERIOD_MAX) return false;
      s.periodQ = q; return true;
    }
    case FINE: s.fine = !s.fine; return true;
    case HOUR: s.hour = (s.hour + dir + 24) % 24; s.timeChanged |= 2; return true;
    case MINUTE: s.min = (s.min + dir + 60) % 60; s.timeChanged |= 2; return true;
    case DAY: {
      int n = daysInMonth(s.mon, s.year);
      s.day = (s.day - 1 + dir + n) % n + 1; s.timeChanged |= 1; return true;
    }
    case MONTH: s.mon = (s.mon - 1 + dir + 12) % 12 + 1; break;
    case YEAR: {
      int y = s.year + dir;
      if (y < 2000 || y > 2099) return false;
      s.year = y; break;
    }
    case H12: s.h12 = !s.h12; return true;
    case SOUND: s.sound = !s.sound; return true;
    case CHIMES: s.chimes = !s.chimes; return true;
    default: return false;
  }
  // Month or year: the day may not exist in the new month (31 March to February)
  int n = daysInMonth(s.mon, s.year);
  if (s.day > n) s.day = n;
  s.timeChanged |= 1;
  return true;
}

MenuAction Menu::key(MenuKey k, MenuSettings &s) {
  const Item &it = ITEMS[sel];
  switch (k) {
    case MK_UP: sel = (sel + N - 1) % N; return MA_NONE;
    case MK_DOWN: sel = (sel + 1) % N; return MA_NONE;
    case MK_LEFT: case MK_RIGHT: return change(it.kind, k == MK_RIGHT ? 1 : -1, s) ? MA_SETTING : MA_NONE;
    case MK_OK:
      if (it.kind == GAME) { argVal = it.arg; return MA_GAME; }
      if (it.kind == SCREEN) { argVal = it.arg; return MA_SCREEN; }
      // On a setting A steps forward and wraps around, so one button does it all
      if (change(it.kind, 1, s)) return MA_SETTING;
      if (it.kind == BRIGHTNESS) { s.bright = BRIGHT[NUM_BRIGHT - 1]; return MA_SETTING; }
      if (it.kind == PERIOD) { s.periodQ = PERIOD_MIN; return MA_SETTING; }
      if (it.kind == YEAR) { s.year = 2000; s.timeChanged |= 1; return MA_SETTING; }
      return MA_NONE;
    case MK_BACK: return MA_CLOSE;
  }
  return MA_NONE;
}

static void textLeft(DisplayList &d, const char *s, float x, float y, float h) {
  d.text(s, x + d.textWidth(s, h) / 2, y, h);
}

// An arrowhead pointing left (dir -1) or right (dir 1) with its tip at x
static void chevron(DisplayList &d, float x, float y, float h, int dir) {
  float xy[] = { x - dir * h * .45f, y + h / 2, x, y, x - dir * h * .45f, y - h / 2 };
  d.path(xy, 3);
}

void Menu::draw(DisplayList &d, const MenuSettings &s) const {
  const float H = .085f, PITCH = .15f, TOP = .58f, LX = -.78f, VX = .2f;
  d.text("MENU", 0, .83f, .13f);
  // Scroll so the chosen line is on screen, with a line of context where there is one
  if (sel < top + 1) top = sel - 1;
  if (sel > top + VISIBLE - 2) top = sel - VISIBLE + 2;
  if (top > N - VISIBLE) top = N - VISIBLE;
  if (top < 0) top = 0;
  for (int i = top; i < N && i < top + VISIBLE; i++) {
    const Item &it = ITEMS[i];
    float y = TOP - (i - top) * PITCH;
    textLeft(d, it.label, LX, y, H);
    char v[24] = "";
    switch (it.kind) {
      case BRIGHTNESS: snprintf(v, sizeof v, s.zMode ? "%d" : "%d (NO Z)", s.bright); break;
      case ZBLANK: snprintf(v, sizeof v, "%s", s.zMode == 0 ? "OFF" : s.zMode == 1 ? "HIGH DARK" : "LOW DARK"); break;
      case PERIOD: snprintf(v, sizeof v, "%.2f US", s.periodQ / 4.0f); break;
      case FINE: snprintf(v, sizeof v, "%s", s.fine ? "ON" : "OFF"); break;
      case HOUR: snprintf(v, sizeof v, "%02d", s.hour); break;
      case MINUTE: snprintf(v, sizeof v, "%02d", s.min); break;
      case DAY: snprintf(v, sizeof v, "%d", s.day); break;
      case MONTH: snprintf(v, sizeof v, "%d", s.mon); break;
      case YEAR: snprintf(v, sizeof v, "%d", s.year); break;
      case H12: snprintf(v, sizeof v, "%s", s.h12 ? "ON" : "OFF"); break;
      case SOUND: snprintf(v, sizeof v, "%s", s.sound ? "ON" : "OFF"); break;
      case CHIMES: snprintf(v, sizeof v, "%s", s.chimes ? "ON" : "OFF"); break;
      default: break;
    }
    if (*v) {
      textLeft(d, v, VX, y, H);
      if (i == sel) {   // arrows around the value: left/right change it
        chevron(d, VX - .06f, y, H, -1);
        chevron(d, VX + d.textWidth(v, H) + .06f, y, H, 1);
      }
    }
  }
  // More lines above or below: a small arrowhead on the right
  const float AX = .85f;
  if (top > 0) { float xy[] = { AX - .04f, TOP - .02f, AX, TOP + .03f, AX + .04f, TOP - .02f }; d.path(xy, 3); }
  if (top + VISIBLE < N) {
    float yb = TOP - (VISIBLE - 1) * PITCH;
    float xy[] = { AX - .04f, yb + .02f, AX, yb - .03f, AX + .04f, yb + .02f }; d.path(xy, 3);
  }
  // The cursor: a triangle left of the chosen line
  float y = TOP - (sel - top) * PITCH, x = LX - .07f;
  float tri[] = { x - .07f, y + .045f, x, y, x - .07f, y - .045f, x - .07f, y + .045f };
  d.path(tri, 4);
  d.text("A SELECT   B BACK", 0, -.86f, .07f);
}
