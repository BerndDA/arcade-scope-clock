// The menu on the scope: pick a game, a clock face or a test screen, set the
// clock, the brightness and the beam. Opened with Menu or Select on the ODROID-GO pad, or m in the
// serial monitor. Up/down choose a line, left/right change a value, A picks,
// B goes back. No Arduino code here, so the host preview can draw it too.
#pragma once
#include "draw.h"

enum MenuKey { MK_UP, MK_DOWN, MK_LEFT, MK_RIGHT, MK_OK, MK_BACK };

// The settings the menu shows and changes
struct MenuSettings {
  int bright;    // percent, one of Menu::BRIGHT
  int zMode;     // Z blanking: 0 off, 1 high = dark, 2 low = dark
  int periodQ;   // time per point in quarter microseconds, 2..32
  bool fine;     // fine lines
  int hour, min, day, mon, year;   // the clock
  bool h12;      // the digital face in 12 hours
  int timeChanged;   // set by key(): 1 the date changed, 2 the hour or minute (seconds start at 0)
  bool sound;    // the SID board: game sounds and music
  bool chimes;   // Westminster chimes every quarter hour (with sound on)
};

enum MenuAction {
  MA_NONE,
  MA_CLOSE,     // back to what was on screen
  MA_GAME,      // play game arg() (2, 3: the digital and analog clock, 4: RING DIVER, 5: SID TUNES)
  MA_SCREEN,    // show test screen arg(): 1 test pattern, 2 dot test, 3 logo
  MA_SETTING,   // a setting changed
};

class Menu {
public:
  MenuAction key(MenuKey k, MenuSettings &s);
  int arg() const { return argVal; }
  void draw(DisplayList &d, const MenuSettings &s) const;

  // Brightness steps. Dimming adds a dark pause after every pass of the beam,
  // so it needs Z blanking: without it the resting beam would burn a dot.
  static const int NUM_BRIGHT = 6;
  static const uint8_t BRIGHT[NUM_BRIGHT];
  static int brightStep(int pct);   // the nearest step at or above pct
  static const int PERIOD_MIN = 2, PERIOD_MAX = 32;

  int sel = 0;
  static const int VISIBLE = 9;   // lines on screen; the list scrolls

private:
  mutable int top = 0;   // first line shown: follows sel
  int argVal = 0;
};
