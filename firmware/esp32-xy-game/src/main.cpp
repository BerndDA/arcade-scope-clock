// The clock's games (CORE GUARD, BEAM RUNNER, RING DIVER) and clock faces
// (firmware/common/scope) on an oscilloscope in XY mode, drawn by an ESP32's two 8-bit DACs.
//   GPIO25 (DAC1) = X, GPIO26 (DAC2) = Y, GPIO4 = Z (blanking, optional).
//   Core 1 does nothing but move the beam: it writes one point per microsecond
//   with interrupts off. Core 0 runs the game at 50 Hz and hands over a new
//   point list per frame.
// Sound: the SID board (hardware/sid) on GPIO13, 18, 19, 21, 22, 23 (see sid_bus.h).
// Controls: the ODROID-GO pad over Bluetooth (Menu or Select opens the menu on
// the scope), buttons to GND on GPIO32 (left), GPIO33 (right), BOOT or GPIO27
// (fire), or keys in the serial monitor (see help()).
#include <Arduino.h>
#include <Preferences.h>
#include <sys/time.h>
#include <soc/gpio_reg.h>
#include <soc/rtc_io_reg.h>
#include "draw.h"
#include "scene.h"
#include "logo.h"
#include "pad.h"
#include "menu.h"
#include "clock.h"
#include "timesync.h"
#include "sound.h"
#include "tunes.h"

static const int PIN_LEFT = 32, PIN_RIGHT = 33, PIN_FIRE = 27, PIN_BOOT = 0, PIN_Z = 4;
static const int SETTLE_DEFAULT = 3;   // dark points after a jump, in µs at the default speed
static const int CPU_MHZ = 240;
static const uint32_t WINDOW_CYCLES = 200 * CPU_MHZ;   // interrupts get a window at least this often

// ---- Hand-over between the game (core 0) and the beam (core 1) ----
// From the heap (in setup): as static data they no longer fit next to the Wi-Fi driver's
static BeamPoint *frames[2];
static volatile int frameLen[2];   // entries (BeamPoint)
static volatile int shown = 0, ready = -1;   // ready: the next frame, -1 = none
static volatile uint32_t periodCycles = CPU_MHZ;   // per point, 1 µs
static volatile uint16_t flipMask = 0;            // XOR on the packed point: inverts axes
static volatile bool swapXY = false;
// Z output: 0 = off (pin stays low), 1 = high is dark, 2 = low is dark
static volatile int zMode = 0;
static volatile int settle = SETTLE_DEFAULT;
static volatile bool greedyOrder = false;
static volatile int brightPct = 100;   // below 100: a dark pause after each pass (needs Z)
static volatile bool fine = false;   // fine lines: a point at every DAC step instead of every 1.5
static const float NORMAL_STEP = .012f, FINE_STEP = 1 / 120.0f;   // 120 DAC steps per unit
static volatile uint32_t passes = 0;

static uint32_t dac1Base, dac2Base;

static inline uint32_t ccount() { uint32_t c; asm volatile("rsr %0, ccount" : "=r"(c)); return c; }

// ---- Core 1: the beam ----
void loop() {
  int r = ready;
  if (r >= 0) { shown = r; ready = -1; }
  const BeamPoint *p = frames[shown];
  int n = frameLen[shown];
  // Z: the register that darkens the beam and the one that lights it
  int z = zMode;
  uint32_t zDark = z == 2 ? GPIO_OUT_W1TC_REG : GPIO_OUT_W1TS_REG;
  uint32_t zLit = z == 2 ? GPIO_OUT_W1TS_REG : GPIO_OUT_W1TC_REG;
  if (!z) REG_WRITE(GPIO_OUT_W1TC_REG, 1u << PIN_Z);   // off: low
  if (n == 0) { if (z) REG_WRITE(zDark, 1u << PIN_Z); delay(1); return; }
  uint16_t flip = flipMask; bool swap = swapXY; uint32_t per = periodCycles;
  portDISABLE_INTERRUPTS();   // an interrupt would leave a bright dot
  uint32_t start = ccount(), next = start, lastWindow = next;
  // Peripheral writes are slow (several hundred ns each) and the other core
  // waits for the bus while one is under way: with a write for X, Y and Z at
  // every point, core 1 kept the bus busy all the time and core 0 crawled.
  // So write a register only when its value changes.
  int lastX = -1, lastY = -1; bool lastDark = true;   // the pass starts dark
  bool prevDark = false;
  for (int i = 0; i < n; i++) {
    BeamPoint b = p[i];
    bool dark = b & BEAM_DARK;
    uint32_t count = beamCount(b);   // point times on this point
    bool jumpStart = dark && !prevDark;
    prevDark = dark;
    // Z first, so the beam is already dark while the DACs jump
    if (z && dark != lastDark) { REG_WRITE(dark ? zDark : zLit, 1u << PIN_Z); lastDark = dark; }
    uint16_t v = (uint16_t)b ^ flip;
    if (swap) v = (uint16_t)(v << 8 | v >> 8);
    int x = v >> 8, y = v & 255;
    if (x != lastX) { WRITE_PERI_REG(RTC_IO_PAD_DAC1_REG, dac1Base | (uint32_t)x << RTC_IO_PDAC1_DAC_S); lastX = x; }
    if (y != lastY) { WRITE_PERI_REG(RTC_IO_PAD_DAC2_REG, dac2Base | (uint32_t)y << RTC_IO_PDAC2_DAC_S); lastY = y; }
    // Interrupts may run for a moment at the start of each jump (dark with Z),
    // and at least every 200 us. With them off for a whole pass (1 to 6 ms)
    // the Bluetooth link to the pad stalled within seconds.
    if (jumpStart || next - lastWindow > WINDOW_CYCLES) {
      portENABLE_INTERRUPTS();
      asm volatile("rsync\n nop\n nop");   // a pending interrupt is taken here
      portDISABLE_INTERRUPTS();
      uint32_t c = ccount();
      if ((int32_t)(c - next) > 0) next = c;   // the point after an interrupt keeps its full time
      lastWindow = next;
    }
    next += per * count;
    while ((int32_t)(ccount() - next) < 0) {}
  }
  if (z) REG_WRITE(zDark, 1u << PIN_Z);   // dark between passes, until the next first point
  portENABLE_INTERRUPTS();
  // Dimmer: the beam stays dark for a while after each pass. Only with Z
  // blanking: without it the resting beam would burn a bright dot.
  int b = brightPct;
  if (z && b < 100) {
    uint32_t pause = (uint32_t)((uint64_t)(next - start) * (100 - b) / b), t0 = ccount();
    while (ccount() - t0 < pause) {}
  }
  passes = passes + 1;   // only this core writes it
}

// ---- Core 0: input, game, display list ----
static ScopeGame coreGuard(core_guard_reset, core_guard_update, core_guard_draw);
static ScopeGame runner(runner_reset, runner_update, runner_draw);
static ScopeGame ringDiver(ring_diver_reset, ring_diver_update, ring_diver_draw);
static ClockFace digitalClock(false), analogClock(true);
static TuneScene tunes;
// The clock faces and the tune player count as games here: Start and g cycle through them too.
// New ones come last, so the saved index of the others stays.
static Scene *const games[] = { &coreGuard, &runner, &digitalClock, &analogClock, &ringDiver, &tunes };
static const char *const gameNames[] = { "CORE GUARD", "BEAM RUNNER", "DIGITAL CLOCK", "ANALOG CLOCK", "RING DIVER", "SID TUNES" };
static const int NUM_GAMES = 6;
static volatile int gameIdx = 0, switchTo = -1;   // switchTo: set by a key, done by the game loop
static bool switchPlay = false;   // with switchTo: start playing at once, not in attract mode
static DisplayList dl;
static int testPattern = 0;   // 0 game, 1 square and circle, 2 dots, 3 the case logo
static uint32_t holdL, holdR, holdF;   // keyboard: a key press holds for a moment (millis)
static Menu menu;
static bool menuOpen = false, menuDirty = false;
static uint32_t menuT;            // last menu input: it closes after 30 s without one
static bool waitRelease = false;  // after the menu the game gets no input until all is released

static Preferences prefs;
static bool soundOn = true, chimesOn = true;   // the SID board; chimes need sound on

// ---- The clock: the system time in UTC, kept by the ESP32's timer, shown in
// the time zone tz (a POSIX TZ string, so summer time switches by itself).
// Set in the menu, over serial, or once after startup over Wi-Fi (NTP) if a
// network is stored: Wi-Fi then goes off again, it shares the radio with the
// pad's Bluetooth link. No battery: lost when the power goes; a time before
// 2000 means it wasn't set.
static const time_t Y2000 = 946684800;
static const char *const TZ_DEFAULT = "CET-1CEST,M3.5.0,M10.5.0/3";   // Germany
static char tz[64], wifiSsid[33], wifiPass[65];

static void applyTz() { setenv("TZ", tz, 1); tzset(); }

ClockTime clockNow() {
  struct timeval tv;
  gettimeofday(&tv, nullptr);
  time_t sec = tv.tv_sec;
  struct tm tm;
  localtime_r(&sec, &tm);
  return { tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_wday,
           tm.tm_hour, tm.tm_min, tm.tm_sec, tv.tv_usec / 1e6f, sec >= Y2000 };
}

// Local time to the system clock (mktime knows the time zone)
static void setClock(int year, int mon, int day, int hour, int min, int sec) {
  if (day > daysInMonth(mon, year)) day = daysInMonth(mon, year);
  struct tm tm = {};
  tm.tm_year = year - 1900; tm.tm_mon = mon - 1; tm.tm_mday = day;
  tm.tm_hour = hour; tm.tm_min = min; tm.tm_sec = sec; tm.tm_isdst = -1;
  struct timeval tv = { mktime(&tm), 0 };
  settimeofday(&tv, nullptr);
}

static void printClock() {
  ClockTime t = clockNow();
  if (t.set) Serial.printf("time %d-%02d-%02d %02d:%02d:%02d\n", t.year, t.mon, t.day, t.hour, t.min, t.sec);
  else Serial.println("time not set: @2026-12-24 18:30 or @18:30 sets it");
}

// Serial line input after @: the command, or the answer to a question it asked
enum LineKind { LINE_CMD, LINE_SSID, LINE_PASS };
static LineKind lineKind = LINE_CMD;
static int lineLen = -1;   // -1: not typing a line

static void syncNow() {
  if (!*wifiSsid) { Serial.println("no Wi-Fi network stored: @wifi"); return; }
  if (timeSyncBusy()) { Serial.println("wifi: already syncing"); return; }
  if (tunesPlaying()) { Serial.println("wifi: not while a tune plays (the heap is short)"); return; }
  timeSyncStart(wifiSsid, wifiPass, tz);
}

// @ in the serial monitor: @YYYY-MM-DD HH:MM[:SS], @HH:MM[:SS], @YYYY-MM-DD, @ alone shows it;
// @wifi asks for the network, @sync gets the time over it now, @tz [POSIX TZ] shows or sets the zone
static void clockCommand(const char *s) {
  if (!strcmp(s, "wifi")) {
    Serial.print("Wi-Fi network (SSID; empty forgets it): ");
    lineKind = LINE_SSID; lineLen = 0; return;
  }
  if (!strcmp(s, "sync")) { syncNow(); return; }
  if (!strncmp(s, "tz", 2) && (!s[2] || s[2] == ' ')) {
    const char *z = s[2] ? s + 3 : "";
    if (*z) {
      strlcpy(tz, z, sizeof tz); applyTz(); prefs.putString("tz", tz);
    }
    Serial.printf("time zone %s (Germany: %s)\n", tz, TZ_DEFAULT);
    printClock();
    return;
  }
  ClockTime t = clockNow();
  if (!t.set) { t.year = 2026; t.mon = 1; t.day = 1; }
  int y, mo, d, h, mi, sec = 0, n;
  if (strchr(s, '-')) {
    n = sscanf(s, "%d-%d-%d %d:%d:%d", &y, &mo, &d, &h, &mi, &sec);
    if (n < 3 || n == 4 || y < 2000 || y > 2099 || mo < 1 || mo > 12 || d < 1 || d > daysInMonth(mo, y)) { Serial.println("? @2026-12-24 18:30"); return; }
    if (n == 3) { h = t.hour; mi = t.min; sec = t.sec; }
  } else if (*s) {
    n = sscanf(s, "%d:%d:%d", &h, &mi, &sec);
    if (n < 2) { Serial.println("? @18:30 or @18:30:15"); return; }
    y = t.year; mo = t.mon; d = t.day;
  } else { printClock(); return; }
  if (h < 0 || h > 23 || mi < 0 || mi > 59 || sec < 0 || sec > 59) { Serial.println("? hours 0-23, minutes and seconds 0-59"); return; }
  setClock(y, mo, d, h, mi, sec);
  printClock();
}

static void saveSettings() {
  prefs.putUChar("z", zMode); prefs.putUChar("settle", settle);
  prefs.putBool("swap", swapXY); prefs.putUShort("flip", flipMask);
  prefs.putUInt("period", periodCycles); prefs.putBool("greedy", greedyOrder); prefs.putUChar("game", gameIdx);
  prefs.putBool("fine", fine); prefs.putUChar("bright", brightPct); prefs.putBool("h12", clockH12);
  prefs.putBool("sound", soundOn); prefs.putBool("chimes", chimesOn);
}

// The answers to @wifi
static void lineAnswer(LineKind k, const char *s) {
  if (k == LINE_SSID) {
    if (!*s) {
      wifiSsid[0] = wifiPass[0] = 0; prefs.remove("ssid"); prefs.remove("pass");
      Serial.println("Wi-Fi network forgotten: no sync at startup"); return;
    }
    strlcpy(wifiSsid, s, sizeof wifiSsid);
    Serial.print("password (empty for an open network): ");
    lineKind = LINE_PASS; lineLen = 0; return;
  }
  strlcpy(wifiPass, s, sizeof wifiPass);
  prefs.putString("ssid", wifiSsid); prefs.putString("pass", wifiPass);
  Serial.println("stored: the clock syncs over it after every start");
  syncNow();
}

static void loadSettings() {
  prefs.begin("xygame");
  zMode = prefs.getUChar("z", 0) % 3; settle = prefs.getUChar("settle", SETTLE_DEFAULT);
  swapXY = prefs.getBool("swap", false); flipMask = prefs.getUShort("flip", 0);
  periodCycles = prefs.getUInt("period", CPU_MHZ); greedyOrder = prefs.getBool("greedy", false);
  fine = prefs.getBool("fine", false); clockH12 = prefs.getBool("h12", false);
  soundOn = prefs.getBool("sound", true); chimesOn = prefs.getBool("chimes", true);
  prefs.getString("tz", TZ_DEFAULT).toCharArray(tz, sizeof tz); applyTz();
  prefs.getString("ssid", "").toCharArray(wifiSsid, sizeof wifiSsid);
  prefs.getString("pass", "").toCharArray(wifiPass, sizeof wifiPass);
  brightPct = Menu::BRIGHT[Menu::brightStep(prefs.getUChar("bright", 100))];
  gameIdx = prefs.getUChar("game", 0) % NUM_GAMES;
}

static void printZ() {
  static const char *names[] = { "off", "on, high = dark", "on, low = dark" };
  Serial.printf("Z blanking %s, %d settle points\n", names[zMode], settle);
}

static void help() {
  Serial.println("\nGames and clocks on the scope (CORE GUARD, BEAM RUNNER, RING DIVER, DIGITAL CLOCK, ANALOG CLOCK, SID TUNES). Keys:");
  Serial.println("  a / left arrow    turn left       d / right arrow  turn right");
  Serial.println("  space / up arrow  fire, jump, start   t  test pattern, dot test, logo, game");
  Serial.println("  x  swap X and Y   1  mirror X     2  mirror Y");
  Serial.println("  + / -  slower / faster beam (brighter / dimmer, less / more flicker)");
  Serial.println("  z  Z blanking (GPIO4): off, high = dark, low = dark");
  Serial.println("  [ / ]  fewer / more dark settle points after a jump");
  Serial.println("  f  fine lines on/off (points closer together, smoother, a little more flicker)");
  Serial.println("  o  stroke order: as drawn (steady) or nearest first (shorter jumps)");
  Serial.println("  Settings are saved.");
  Serial.println("  g  next game or clock (or hold both direction buttons for 1 s, or Start on the pad)");
  Serial.println("  @  set the clock, then enter: @2026-12-24 18:30, @18:30:15 or @2026-12-24; @ alone shows it");
  Serial.println("     @wifi  store a Wi-Fi network: the time comes from NTP once after every start");
  Serial.println("     @sync  sync now      @tz  show or set the time zone (POSIX TZ string)");
  Serial.println("  b  show the ODROID-GO pad's reports");
  Serial.println("  c  play the hour chime now (sound on the SID board)");
  Serial.println("  m  menu on the scope (Menu or Select on the pad): w/s or arrows choose,");
  Serial.println("     a/d change, space or enter picks, m or q goes back");
  Serial.println("  ?  this help");
}

static MenuSettings menuSettings() {
  ClockTime t = clockNow();
  if (!t.set) { t.year = 2026; t.mon = 1; t.day = 1; }   // a sensible start for setting the date
  return { brightPct, zMode, (int)(periodCycles / (CPU_MHZ / 4)), fine,
           t.hour, t.min, t.day, t.mon, t.year, clockH12, 0, soundOn, chimesOn };
}

static void openMenu() { menuOpen = true; menuT = millis(); Serial.println("menu"); }

static void closeMenu() {
  menuOpen = false; waitRelease = true;
  if (menuDirty) { saveSettings(); menuDirty = false; }
}

static void menuKey(MenuKey k) {
  menuT = millis();
  MenuSettings s = menuSettings();
  switch (menu.key(k, s)) {
    case MA_SETTING:
      brightPct = s.bright; zMode = s.zMode; periodCycles = s.periodQ * (CPU_MHZ / 4); fine = s.fine;
      clockH12 = s.h12;
      if (soundOn && !s.sound) soundStop();
      soundOn = s.sound; chimesOn = s.chimes;
      if (s.timeChanged) {   // a new hour or minute starts at second 0
        setClock(s.year, s.mon, s.day, s.hour, s.min, s.timeChanged & 2 ? 0 : clockNow().sec);
        printClock();
        break;
      }
      menuDirty = true;
      Serial.printf("brightness %d%s, %.2f us per point, fine lines %s, ", brightPct, zMode ? "" : " (needs Z)",
                    periodCycles / (float)CPU_MHZ, fine ? "on" : "off");
      printZ();
      break;
    case MA_GAME: switchTo = menu.arg(); switchPlay = true; closeMenu(); break;
    case MA_SCREEN: testPattern = menu.arg(); closeMenu(); break;
    case MA_CLOSE: closeMenu(); break;
    case MA_NONE: break;
  }
}

// Menu keys from the serial monitor; false if c isn't one
static bool menuChar(char c) {
  switch (c) {
    case 'w': case 'W': menuKey(MK_UP); return true;
    case 's': case 'S': menuKey(MK_DOWN); return true;
    case 'a': case 'A': menuKey(MK_LEFT); return true;
    case 'd': case 'D': menuKey(MK_RIGHT); return true;
    case ' ': case '\r': menuKey(MK_OK); return true;   // not \n: enter may send both
    case 'm': case 'M': case 'q': case 'Q': case 8: case 127: menuKey(MK_BACK); return true;
  }
  return false;
}

static void key(char c) {
  static int esc = 0;
  uint32_t now = millis(), hold = now + 160;
  static char line[72];
  static bool afterCR = false;
  bool crlf = afterCR && c == '\n';   // the \n of a \r\n: the line already ended
  afterCR = c == '\r';
  if (crlf) return;
  if (lineLen >= 0) {        // a line after @: echoed (the password as *), ends with enter
    if (c == '\r' || c == '\n') {
      Serial.println(); line[lineLen] = 0; lineLen = -1;
      LineKind k = lineKind; lineKind = LINE_CMD;
      if (k == LINE_CMD) clockCommand(line); else lineAnswer(k, line);
    }
    else if ((c == 8 || c == 127) && lineLen > 0) { lineLen--; Serial.print("\b \b"); }
    else if (c >= ' ' && lineLen < (int)sizeof line - 1) { line[lineLen++] = c; Serial.print(lineKind == LINE_PASS ? '*' : c); }
    return;
  }
  if (c == '@') { lineLen = 0; lineKind = LINE_CMD; Serial.print('@'); return; }
  if (esc == 1) { esc = c == '[' ? 2 : 0; return; }
  if (esc == 2) {
    esc = 0;
    if (menuOpen) {
      if (c == 'A') menuKey(MK_UP); else if (c == 'B') menuKey(MK_DOWN);
      else if (c == 'C') menuKey(MK_RIGHT); else if (c == 'D') menuKey(MK_LEFT);
      return;
    }
    if (c == 'D') holdL = hold; else if (c == 'C') holdR = hold; else if (c == 'A') holdF = hold;
    return;
  }
  if (menuOpen && menuChar(c)) return;
  switch (c) {
    case 27: esc = 1; break;
    case 'm': case 'M': openMenu(); return;
    case 'a': case 'A': holdL = hold; break;
    case 'd': case 'D': holdR = hold; break;
    case ' ': case 'w': case 'W': holdF = hold; break;
    case 't': case 'T': {
      static const char *names[] = { "game", "test pattern", "dot test: the beam rests on 9 points", "logo" };
      testPattern = (testPattern + 1) % 4; Serial.println(names[testPattern]); break;
    }
    case 'x': case 'X': swapXY = !swapXY; Serial.printf("swap X/Y %s\n", swapXY ? "on" : "off"); break;
    case '1': flipMask ^= 0xFF00; Serial.printf("X %s\n", flipMask & 0xFF00 ? "mirrored" : "normal"); break;
    case '2': flipMask ^= 0x00FF; Serial.printf("Y %s\n", flipMask & 0x00FF ? "mirrored" : "normal"); break;
    case '+': if (periodCycles < 8 * CPU_MHZ) periodCycles += CPU_MHZ / 4; Serial.printf("%.2f us per point\n", periodCycles / (float)CPU_MHZ); break;
    case '-': if (periodCycles > CPU_MHZ / 2) periodCycles -= CPU_MHZ / 4; Serial.printf("%.2f us per point\n", periodCycles / (float)CPU_MHZ); break;
    case 'z': case 'Z': zMode = (zMode + 1) % 3; printZ(); break;
    case '[': if (settle > 0) settle = settle - 1; printZ(); break;
    case 'c': case 'C': {
      ClockTime t = clockNow();
      if (soundOn && !tunesPlaying()) soundChime(SD_CHIME_HOUR, t.hour % 12);
      Serial.println(soundOn ? "chime" : "sound is off (menu)");
      return;
    }
    case 'b': case 'B': { static bool on = false; on = !on; padSetLog(on); Serial.printf("pad reports %s\n", on ? "shown" : "hidden"); return; }
    case 'g': case 'G': switchTo = (gameIdx + 1) % NUM_GAMES; return;   // saved when the loop switches
    case 'f': case 'F': fine = !fine; Serial.printf("fine lines %s\n", fine ? "on" : "off"); break;
    case 'o': case 'O': greedyOrder = !greedyOrder; Serial.printf("stroke order: %s\n", greedyOrder ? "nearest first" : "as drawn"); break;
    case ']': if (settle < 20) settle = settle + 1; printZ(); break;
    case '?': case 'h': help(); printZ(); break;
  }
  if (c && strchr("xX12+-zZ[]oOfF", c)) saveSettings();   // not the game keys: flash wear
}

static void drawTest(DisplayList &d) {
  d.line(-1, -1, 1, -1); d.line(1, -1, 1, 1); d.line(1, 1, -1, 1); d.line(-1, 1, -1, -1);
  d.line(-.1f, 0, .1f, 0); d.line(0, -.1f, 0, .1f);
  d.circle(0, 0, .5f);
  d.circle(.75f, .75f, .1f, 0x0F);   // top half, upper right: shows if an axis is mirrored
  d.text("XY TEST", 0, -.75f, .14f);
}

// Nine dots, each held for 150 points: the beam rests long enough for any lag
// to die out, so the dots show where the DACs really put it. A rectangle here
// and a skewed square in the test pattern means the error is in how the
// signal changes (probes, cables, amplifiers), not in the levels.
static void drawDots(DisplayList &d) {
  for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) d.dot(i * .9f, j * .9f, 150);
}

// A held direction repeats in the menu: once on press, then after 400 ms every 120 ms
struct Repeat { bool down; uint32_t next; };
static bool repeat(Repeat &r, bool down, uint32_t now) {
  if (!down) { r.down = false; return false; }
  if (!r.down) { r.down = true; r.next = now + 400; return true; }
  if ((int32_t)(now - r.next) >= 0) { r.next = now + 120; return true; }
  return false;
}

static void gameTask(void *) {
  Serial.begin(115200);   // here, so the UART interrupt runs on core 0
  delay(300);
  help();
  printZ();
  if (*wifiSsid) syncNow(); else printClock();
  games[gameIdx]->reset(true);
  Serial.printf("game: %s\n", gameNames[gameIdx]);
  uint32_t bothSince = 0;
  TickType_t wake = xTaskGetTickCount();
  uint32_t statT = millis(), statPasses = passes, tUpd = 0, tDraw = 0, tFin = 0;
  int frames50 = 0;
  for (;;) {
    while (Serial.available()) key((char)Serial.read());
    uint32_t now = millis();
    Input in;
    in.left = !digitalRead(PIN_LEFT) || (int32_t)(holdL - now) > 0;
    in.right = !digitalRead(PIN_RIGHT) || (int32_t)(holdR - now) > 0;
    in.fire = !digitalRead(PIN_FIRE) || !digitalRead(PIN_BOOT) || (int32_t)(holdF - now) > 0;
    // ODROID-GO pad: d-pad left/right, A, B or d-pad up fire, Start = next game,
    // Menu or Select open and close the menu
    PadState pad = padState();
    static uint8_t padPrev = 0;
    static Repeat repU, repD, repL, repR;
    uint8_t pressed = pad.buttons & ~padPrev;
    padPrev = pad.buttons;
    if (menuOpen) {
      if (pressed & 0x14) closeMenu();
      else {
        if (pressed & 0x01) menuKey(MK_OK);
        if (pressed & 0x02) menuKey(MK_BACK);
      }
      if (repeat(repU, pad.up, now)) menuKey(MK_UP);
      if (repeat(repD, pad.down, now)) menuKey(MK_DOWN);
      if (repeat(repL, pad.left, now)) menuKey(MK_LEFT);
      if (repeat(repR, pad.right, now)) menuKey(MK_RIGHT);
      if (menuOpen && now - menuT > 30000) closeMenu();
    } else if (pad.connected) {
      if (pressed & 0x14) openMenu();
      in.left |= pad.left; in.right |= pad.right;
      in.fire |= pad.up || (pad.buttons & 0x03);
      if (pressed & 0x08) switchTo = (gameIdx + 1) % NUM_GAMES;
    }
    // After the menu: the button that closed it shouldn't fire or start the game
    if (waitRelease) {
      if (in.left || in.right || in.fire) in = Input{};
      else waitRelease = false;
    }
    uint32_t t0 = micros();
    // Both direction buttons held for a second: the next game
    bool both = !digitalRead(PIN_LEFT) && !digitalRead(PIN_RIGHT);
    if (!both) bothSince = 0;
    else if (!bothSince) bothSince = now;
    else if (now - bothSince > 1000) { switchTo = (gameIdx + 1) % NUM_GAMES; bothSince = now + 100000; }
    if (switchTo >= 0) {
      if (switchTo != gameIdx) games[gameIdx]->leave();
      gameIdx = switchTo; switchTo = -1; testPattern = 0;
      games[gameIdx]->reset(!switchPlay); switchPlay = false;
      Serial.printf("game: %s\n", gameNames[gameIdx]);
      saveSettings();
    }
    if (!menuOpen) games[gameIdx]->update(1.0f / 50, in);   // the game waits behind the menu
    // BEAM RUNNER's theme while a game runs (not in attract mode or after game over), as in the simulator
    int rs = runner_state();
    soundMusic(soundOn && games[gameIdx] == &runner && !testPattern && rs != RUNNER_ATTRACT && rs != RUNNER_OVER);
    // The chimes every quarter hour, once
    {
      static int lastChime = -1;
      ClockTime t = clockNow();
      if (soundOn && chimesOn && !tunesPlaying() && t.set && t.min % 15 == 0 && t.sec == 0 && t.hour * 60 + t.min != lastChime) {
        lastChime = t.hour * 60 + t.min;
        soundChime(t.min == 0 ? SD_CHIME_HOUR : t.min / 15 - 1, t.hour % 12);
      }
    }
    uint32_t t1 = micros();

    while (ready >= 0) vTaskDelay(1);   // the beam hasn't taken the last frame yet
    int back = 1 - shown;
    uint32_t td = micros();
    dl.begin();
    dl.settle = zMode ? settle : 0;   // without Z the fixed part would only make bright dots
    dl.greedy = greedyOrder;
    dl.step = fine && !menuOpen ? FINE_STEP : NORMAL_STEP;   // the menu with fine lines wouldn't fit in a frame
    if (menuOpen) menu.draw(dl, menuSettings());
    else if (testPattern == 1) drawTest(dl); else if (testPattern == 2) drawDots(dl); else if (testPattern == 3) drawLogo(dl); else games[gameIdx]->draw(dl);
    uint32_t t2 = micros();
    if (t2 - td > tDraw) tDraw = t2 - td;
    frameLen[back] = dl.finish(frames[back], DisplayList::MAX_OUT);
    int framePoints = dl.points;
    uint32_t t3 = micros();
    if (t1 - t0 > tUpd) tUpd = t1 - t0;
    if (t3 - t2 > tFin) tFin = t3 - t2;
    ready = back;

    if (++frames50 >= 250) {   // every 5 s
      uint32_t ms = millis() - statT;
      Serial.printf("%d points per frame, beam %.0f passes/s, slowest frame: update %.1f ms, draw %.1f ms, order %.1f ms, %u bytes free\n",
                    framePoints, (passes - statPasses) * 1000.0f / ms, tUpd / 1000.0f, tDraw / 1000.0f, tFin / 1000.0f,
                    (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
      if (tunesPlaying()) Serial.printf("tune: emulator %d %% of core 0\n", tunesLoad());
      tUpd = tDraw = tFin = 0;
      statT = millis(); statPasses = passes; frames50 = 0;
    }
    // A frame that took longer than 20 ms doesn't block here, so yield anyway:
    // the idle task must run, or the task watchdog resets the chip.
    if (!xTaskDelayUntil(&wake, pdMS_TO_TICKS(20))) { vTaskDelay(1); wake = xTaskGetTickCount(); }
  }
}

void setup() {
  pinMode(PIN_LEFT, INPUT_PULLUP); pinMode(PIN_RIGHT, INPUT_PULLUP);
  pinMode(PIN_FIRE, INPUT_PULLUP); pinMode(PIN_BOOT, INPUT_PULLUP);
  loadSettings();
  scope_srand(esp_random());   // the games' random numbers (firmware/common/scope)
  for (auto &f : frames) f = (BeamPoint *)heap_caps_calloc(DisplayList::MAX_OUT, sizeof(BeamPoint), MALLOC_CAP_INTERNAL | MALLOC_CAP_32BIT);
  pinMode(PIN_Z, OUTPUT);
  digitalWrite(PIN_Z, zMode == 1 ? HIGH : LOW);   // dark until the first frame (off: low)
  // dacWrite powers the DAC pads and switches the cosine generator off; after
  // that the loop writes the value field directly, a single register write each.
  dacWrite(25, 128); dacWrite(26, 128);
  dac1Base = READ_PERI_REG(RTC_IO_PAD_DAC1_REG) & ~(RTC_IO_PDAC1_DAC << RTC_IO_PDAC1_DAC_S);
  dac2Base = READ_PERI_REG(RTC_IO_PAD_DAC2_REG) & ~(RTC_IO_PDAC2_DAC << RTC_IO_PDAC2_DAC_S);
  padBegin();
  soundBegin();
  sceneSfx = [](int e) { if (soundOn) soundSfx(e); };
  xTaskCreatePinnedToCore(gameTask, "game", 8192, nullptr, 2, nullptr, 0);
}
