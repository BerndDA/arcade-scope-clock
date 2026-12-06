// The simulator's games (CORE GUARD, BEAM RUNNER) on an oscilloscope in XY mode,
// drawn by an ESP32's two 8-bit DACs.
//   GPIO25 (DAC1) = X, GPIO26 (DAC2) = Y, GPIO4 = Z (blanking, optional).
//   Core 1 does nothing but move the beam: it writes one point per microsecond
//   with interrupts off. Core 0 runs the game at 50 Hz and hands over a new
//   point list per frame.
// Controls: buttons to GND on GPIO32 (left), GPIO33 (right), BOOT or GPIO27 (fire),
// or keys in the serial monitor (see help()).
#include <Arduino.h>
#include <Preferences.h>
#include <soc/gpio_reg.h>
#include <soc/rtc_io_reg.h>
#include "draw.h"
#include "game.h"
#include "runner.h"
#include "logo.h"
#include "pad.h"

static const int PIN_LEFT = 32, PIN_RIGHT = 33, PIN_FIRE = 27, PIN_BOOT = 0, PIN_Z = 4;
static const int SETTLE_DEFAULT = 3;   // dark points after a jump, in µs at the default speed
static const int CPU_MHZ = 240;

// ---- Hand-over between the game (core 0) and the beam (core 1) ----
static BeamPoint frames[2][DisplayList::MAX_OUT];
static volatile int frameLen[2];
static volatile int shown = 0, ready = -1;   // ready: the next frame, -1 = none
static volatile uint32_t periodCycles = CPU_MHZ;   // per point, 1 µs
static volatile uint16_t flipMask = 0;            // XOR on the packed point: inverts axes
static volatile bool swapXY = false;
// Z output: 0 = off (pin stays low), 1 = high is dark, 2 = low is dark
static volatile int zMode = 0;
static volatile int settle = SETTLE_DEFAULT;
static volatile bool greedyOrder = false;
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
  uint32_t next = ccount();
  // Peripheral writes are slow (several hundred ns each) and the other core
  // waits for the bus while one is under way: with a write for X, Y and Z at
  // every point, core 1 kept the bus busy all the time and core 0 crawled.
  // So write a register only when its value changes.
  int lastX = -1, lastY = -1; bool lastDark = true;   // the pass starts dark
  for (int i = 0; i < n; i++) {
    BeamPoint b = p[i];
    bool dark = b & BEAM_DARK;
    // Z first, so the beam is already dark while the DACs jump
    if (z && dark != lastDark) { REG_WRITE(dark ? zDark : zLit, 1u << PIN_Z); lastDark = dark; }
    uint16_t v = (uint16_t)b ^ flip;
    if (swap) v = (uint16_t)(v << 8 | v >> 8);
    int x = v >> 8, y = v & 255;
    if (x != lastX) { WRITE_PERI_REG(RTC_IO_PAD_DAC1_REG, dac1Base | (uint32_t)x << RTC_IO_PDAC1_DAC_S); lastX = x; }
    if (y != lastY) { WRITE_PERI_REG(RTC_IO_PAD_DAC2_REG, dac2Base | (uint32_t)y << RTC_IO_PDAC2_DAC_S); lastY = y; }
    next += per;
    while ((int32_t)(ccount() - next) < 0) {}
  }
  if (z) REG_WRITE(zDark, 1u << PIN_Z);   // dark between passes, until the next first point
  portENABLE_INTERRUPTS();
  passes = passes + 1;   // only this core writes it
}

// ---- Core 0: input, game, display list ----
static Game coreGuard;
static Runner runner;
static Scene *const games[] = { &coreGuard, &runner };
static const char *const gameNames[] = { "CORE GUARD", "BEAM RUNNER" };
static const int NUM_GAMES = 2;
static volatile int gameIdx = 0, switchTo = -1;   // switchTo: set by a key, done by the game loop
static DisplayList dl;
static int testPattern = 0;   // 0 game, 1 square and circle, 2 dots, 3 the case logo
static uint32_t holdL, holdR, holdF;   // keyboard: a key press holds for a moment (millis)

static Preferences prefs;

static void saveSettings() {
  prefs.putUChar("z", zMode); prefs.putUChar("settle", settle);
  prefs.putBool("swap", swapXY); prefs.putUShort("flip", flipMask);
  prefs.putUInt("period", periodCycles); prefs.putBool("greedy", greedyOrder); prefs.putUChar("game", gameIdx);
  prefs.putBool("fine", fine);
}

static void loadSettings() {
  prefs.begin("xygame");
  zMode = prefs.getUChar("z", 0) % 3; settle = prefs.getUChar("settle", SETTLE_DEFAULT);
  swapXY = prefs.getBool("swap", false); flipMask = prefs.getUShort("flip", 0);
  periodCycles = prefs.getUInt("period", CPU_MHZ); greedyOrder = prefs.getBool("greedy", false);
  fine = prefs.getBool("fine", false);
  gameIdx = prefs.getUChar("game", 0) % NUM_GAMES;
}

static void printZ() {
  static const char *names[] = { "off", "on, high = dark", "on, low = dark" };
  Serial.printf("Z blanking %s, %d settle points\n", names[zMode], settle);
}

static void help() {
  Serial.println("\nGames on the scope (CORE GUARD, BEAM RUNNER). Keys:");
  Serial.println("  a / left arrow    turn left       d / right arrow  turn right");
  Serial.println("  space / up arrow  fire, jump, start   t  test pattern, dot test, logo, game");
  Serial.println("  x  swap X and Y   1  mirror X     2  mirror Y");
  Serial.println("  + / -  slower / faster beam (brighter / dimmer, less / more flicker)");
  Serial.println("  z  Z blanking (GPIO4): off, high = dark, low = dark");
  Serial.println("  [ / ]  fewer / more dark settle points after a jump");
  Serial.println("  f  fine lines on/off (points closer together, smoother, a little more flicker)");
  Serial.println("  o  stroke order: as drawn (steady) or nearest first (shorter jumps)");
  Serial.println("  Settings are saved.");
  Serial.println("  g  next game (or hold both direction buttons for 1 s, or Start on the pad)");
  Serial.println("  b  show the ODROID-GO pad's reports");
  Serial.println("  ?  this help");
}

static void key(char c) {
  static int esc = 0;
  uint32_t now = millis(), hold = now + 160;
  if (esc == 1) { esc = c == '[' ? 2 : 0; return; }
  if (esc == 2) {
    esc = 0;
    if (c == 'D') holdL = hold; else if (c == 'C') holdR = hold; else if (c == 'A') holdF = hold;
    return;
  }
  switch (c) {
    case 27: esc = 1; break;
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

static void gameTask(void *) {
  Serial.begin(115200);   // here, so the UART interrupt runs on core 0
  delay(300);
  help();
  printZ();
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
    // ODROID-GO pad: d-pad left/right, A, B or d-pad up fire, Start = next game
    PadState pad = padState();
    static bool startPrev = false;
    if (pad.connected) {
      in.left |= pad.left; in.right |= pad.right;
      in.fire |= pad.up || (pad.buttons & 0x03);
      bool start = pad.buttons & 0x08;
      if (start && !startPrev) switchTo = (gameIdx + 1) % NUM_GAMES;
      startPrev = start;
    }
    uint32_t t0 = micros();
    // Both direction buttons held for a second: the next game
    bool both = !digitalRead(PIN_LEFT) && !digitalRead(PIN_RIGHT);
    if (!both) bothSince = 0;
    else if (!bothSince) bothSince = now;
    else if (now - bothSince > 1000) { switchTo = (gameIdx + 1) % NUM_GAMES; bothSince = now + 100000; }
    if (switchTo >= 0) {
      gameIdx = switchTo; switchTo = -1;
      games[gameIdx]->reset(true);
      Serial.printf("game: %s\n", gameNames[gameIdx]);
      saveSettings();
    }
    games[gameIdx]->update(1.0f / 50, in);
    uint32_t t1 = micros();

    while (ready >= 0) vTaskDelay(1);   // the beam hasn't taken the last frame yet
    int back = 1 - shown;
    uint32_t td = micros();
    dl.begin();
    dl.settle = zMode ? settle : 0;   // without Z the fixed part would only make bright dots
    dl.greedy = greedyOrder;
    dl.step = fine ? FINE_STEP : NORMAL_STEP;
    if (testPattern == 1) drawTest(dl); else if (testPattern == 2) drawDots(dl); else if (testPattern == 3) drawLogo(dl); else games[gameIdx]->draw(dl);
    uint32_t t2 = micros();
    if (t2 - td > tDraw) tDraw = t2 - td;
    frameLen[back] = dl.finish(frames[back], DisplayList::MAX_OUT);
    uint32_t t3 = micros();
    if (t1 - t0 > tUpd) tUpd = t1 - t0;
    if (t3 - t2 > tFin) tFin = t3 - t2;
    ready = back;

    if (++frames50 >= 250) {   // every 5 s
      uint32_t ms = millis() - statT;
      Serial.printf("%d points per frame, beam %.0f passes/s, slowest frame: update %.1f ms, draw %.1f ms, order %.1f ms\n",
                    frameLen[back], (passes - statPasses) * 1000.0f / ms, tUpd / 1000.0f, tDraw / 1000.0f, tFin / 1000.0f);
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
  pinMode(PIN_Z, OUTPUT);
  digitalWrite(PIN_Z, zMode == 1 ? HIGH : LOW);   // dark until the first frame (off: low)
  // dacWrite powers the DAC pads and switches the cosine generator off; after
  // that the loop writes the value field directly, a single register write each.
  dacWrite(25, 128); dacWrite(26, 128);
  dac1Base = READ_PERI_REG(RTC_IO_PAD_DAC1_REG) & ~(RTC_IO_PDAC1_DAC << RTC_IO_PDAC1_DAC_S);
  dac2Base = READ_PERI_REG(RTC_IO_PAD_DAC2_REG) & ~(RTC_IO_PDAC2_DAC << RTC_IO_PDAC2_DAC_S);
  padBegin();
  xTaskCreatePinnedToCore(gameTask, "game", 8192, nullptr, 2, nullptr, 0);
}
