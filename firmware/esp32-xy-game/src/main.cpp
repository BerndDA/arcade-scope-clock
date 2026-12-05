// CORE GUARD on an oscilloscope in XY mode, drawn by an ESP32's two 8-bit DACs.
//   GPIO25 (DAC1) = X, GPIO26 (DAC2) = Y.
//   Core 1 does nothing but move the beam: it writes one point per microsecond
//   with interrupts off. Core 0 runs the game at 50 Hz and hands over a new
//   point list per frame.
// Controls: buttons to GND on GPIO32 (left), GPIO33 (right), BOOT or GPIO27 (fire),
// or keys in the serial monitor (see help()).
#include <Arduino.h>
#include <soc/rtc_io_reg.h>
#include "draw.h"
#include "game.h"

static const int PIN_LEFT = 32, PIN_RIGHT = 33, PIN_FIRE = 27, PIN_BOOT = 0;
static const int CPU_MHZ = 240;

// ---- Hand-over between the game (core 0) and the beam (core 1) ----
static XYPoint frames[2][DisplayList::MAX_OUT];
static volatile int frameLen[2];
static volatile int shown = 0, ready = -1;   // ready: the next frame, -1 = none
static volatile uint32_t periodCycles = CPU_MHZ;   // per point, 1 µs
static volatile uint16_t flipMask = 0;            // XOR on the packed point: inverts axes
static volatile bool swapXY = false;
static volatile uint32_t passes = 0;

static uint32_t dac1Base, dac2Base;

static inline uint32_t ccount() { uint32_t c; asm volatile("rsr %0, ccount" : "=r"(c)); return c; }

// ---- Core 1: the beam ----
void loop() {
  int r = ready;
  if (r >= 0) { shown = r; ready = -1; }
  const XYPoint *p = frames[shown];
  int n = frameLen[shown];
  if (n == 0) { delay(1); return; }
  uint16_t flip = flipMask; bool swap = swapXY; uint32_t per = periodCycles;
  portDISABLE_INTERRUPTS();   // an interrupt would leave a bright dot
  uint32_t next = ccount();
  for (int i = 0; i < n; i++) {
    uint16_t v = p[i] ^ flip;
    if (swap) v = (uint16_t)(v << 8 | v >> 8);
    WRITE_PERI_REG(RTC_IO_PAD_DAC1_REG, dac1Base | (uint32_t)(v >> 8) << RTC_IO_PDAC1_DAC_S);
    WRITE_PERI_REG(RTC_IO_PAD_DAC2_REG, dac2Base | (uint32_t)(v & 255) << RTC_IO_PDAC2_DAC_S);
    next += per;
    while ((int32_t)(ccount() - next) < 0) {}
  }
  portENABLE_INTERRUPTS();
  passes = passes + 1;   // only this core writes it
}

// ---- Core 0: input, game, display list ----
static Game game;
static DisplayList dl;
static bool testPattern = false;
static uint32_t holdL, holdR, holdF;   // keyboard: a key press holds for a moment (millis)

static void help() {
  Serial.println("\nCORE GUARD on the scope. Keys:");
  Serial.println("  a / left arrow    turn left       d / right arrow  turn right");
  Serial.println("  space / up arrow  fire (starts)   t  test pattern on/off");
  Serial.println("  x  swap X and Y   1  mirror X     2  mirror Y");
  Serial.println("  + / -  slower / faster beam (brighter / dimmer, less / more flicker)");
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
    case 't': case 'T': testPattern = !testPattern; break;
    case 'x': case 'X': swapXY = !swapXY; Serial.printf("swap X/Y %s\n", swapXY ? "on" : "off"); break;
    case '1': flipMask ^= 0xFF00; Serial.printf("X %s\n", flipMask & 0xFF00 ? "mirrored" : "normal"); break;
    case '2': flipMask ^= 0x00FF; Serial.printf("Y %s\n", flipMask & 0x00FF ? "mirrored" : "normal"); break;
    case '+': if (periodCycles < 8 * CPU_MHZ) periodCycles += CPU_MHZ / 4; Serial.printf("%.2f us per point\n", periodCycles / (float)CPU_MHZ); break;
    case '-': if (periodCycles > CPU_MHZ / 2) periodCycles -= CPU_MHZ / 4; Serial.printf("%.2f us per point\n", periodCycles / (float)CPU_MHZ); break;
    case '?': case 'h': help(); break;
  }
}

static void drawTest(DisplayList &d) {
  d.line(-1, -1, 1, -1); d.line(1, -1, 1, 1); d.line(1, 1, -1, 1); d.line(-1, 1, -1, -1);
  d.line(-.1f, 0, .1f, 0); d.line(0, -.1f, 0, .1f);
  d.circle(0, 0, .5f);
  d.circle(.75f, .75f, .1f, 0x0F);   // top half, upper right: shows if an axis is mirrored
  d.text("XY TEST", 0, -.75f, .14f);
}

static void gameTask(void *) {
  Serial.begin(115200);   // here, so the UART interrupt runs on core 0
  delay(300);
  help();
  game.reset(true);
  TickType_t wake = xTaskGetTickCount();
  uint32_t statT = millis(), statPasses = passes;
  int frames50 = 0;
  for (;;) {
    while (Serial.available()) key((char)Serial.read());
    uint32_t now = millis();
    Input in;
    in.left = !digitalRead(PIN_LEFT) || (int32_t)(holdL - now) > 0;
    in.right = !digitalRead(PIN_RIGHT) || (int32_t)(holdR - now) > 0;
    in.fire = !digitalRead(PIN_FIRE) || !digitalRead(PIN_BOOT) || (int32_t)(holdF - now) > 0;
    game.update(1.0f / 50, in);

    while (ready >= 0) vTaskDelay(1);   // the beam hasn't taken the last frame yet
    int back = 1 - shown;
    dl.begin();
    if (testPattern) drawTest(dl); else game.draw(dl);
    frameLen[back] = dl.finish(frames[back], DisplayList::MAX_OUT);
    ready = back;

    if (++frames50 >= 250) {   // every 5 s
      uint32_t ms = millis() - statT;
      Serial.printf("%d points per frame, beam %.0f passes/s\n", frameLen[back], (passes - statPasses) * 1000.0f / ms);
      statT = millis(); statPasses = passes; frames50 = 0;
    }
    vTaskDelayUntil(&wake, pdMS_TO_TICKS(20));
  }
}

void setup() {
  pinMode(PIN_LEFT, INPUT_PULLUP); pinMode(PIN_RIGHT, INPUT_PULLUP);
  pinMode(PIN_FIRE, INPUT_PULLUP); pinMode(PIN_BOOT, INPUT_PULLUP);
  // dacWrite powers the DAC pads and switches the cosine generator off; after
  // that the loop writes the value field directly, a single register write each.
  dacWrite(25, 128); dacWrite(26, 128);
  dac1Base = READ_PERI_REG(RTC_IO_PAD_DAC1_REG) & ~(RTC_IO_PDAC1_DAC << RTC_IO_PDAC1_DAC_S);
  dac2Base = READ_PERI_REG(RTC_IO_PAD_DAC2_REG) & ~(RTC_IO_PDAC2_DAC << RTC_IO_PDAC2_DAC_S);
  xTaskCreatePinnedToCore(gameTask, "game", 8192, nullptr, 2, nullptr, 0);
}
