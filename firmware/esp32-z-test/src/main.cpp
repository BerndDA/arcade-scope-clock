// Z input test: how many grey levels the oscilloscope's Z (intensity) input shows, and how fast
// it follows. Y-t mode, a raster picture: every sweep of the time base is one line.
//   GPIO26 (DAC2) = Y: the line's height, a step lower each line
//   GPIO25 (DAC1) = Z: the brightness along the line, 256 levels (0 = dark on the HM 412)
//   GPIO4         = a pulse at the start of each line, to the external trigger input
// One pixel is 1 us; a line is 200 pixels, the width of the screen at 20 us/cm.
// Core 1 only drives the outputs, with interrupts off during each line; core 0 reads the keys
// and draws the next picture. Keys: see help().
#include <Arduino.h>
#include <math.h>
#include <soc/gpio_reg.h>
#include <soc/rtc_io_reg.h>

static const int PIN_TRIG = 4, PIN_ZD = 27, CPU_MHZ = 240;   // PIN_ZD: Z as on/off (key d)
static const int PIX = 200;     // pixels per line, 1 us each
static const int LINES = 48;    // lines per picture, top to bottom
static const int Y_TOP = 220, Y_BOTTOM = 40;   // DAC codes of the first and the last line
static const int SPEED_US[8] = { 1, 2, 3, 4, 6, 8, 12, 16 };   // speed test: one band each

static uint8_t pics[2][LINES][PIX];
static volatile int shown = 0, ready = -1;   // ready: the next picture, -1 = none
static volatile int gapUs = 40;              // dark time after a line: the sweep's retrace and hold-off
static volatile bool invertZ = false;        // true: high is dark
static volatile bool digitalZ = false;       // also drive PIN_ZD: high from level 128 up (low = dark)
static volatile bool fineSpeed = false;      // key 5: on/off stripes on PIN_ZD, timed to the cycle
static const uint32_t FINE_HALF[8] = { 30, 45, 60, 90, 120, 180, 240, 480 };   // cycles: 0.125 .. 2 us
static volatile uint32_t frames = 0;
static uint32_t dac1Base, dac2Base;

static inline uint32_t ccount() { uint32_t c; asm volatile("rsr %0, ccount" : "=r"(c)); return c; }
static inline void wait(uint32_t until) { while ((int32_t)(ccount() - until) < 0) {} }
static inline void setZ(int v) { WRITE_PERI_REG(RTC_IO_PAD_DAC1_REG, dac1Base | (uint32_t)v << RTC_IO_PDAC1_DAC_S); }
static inline void setY(int v) { WRITE_PERI_REG(RTC_IO_PAD_DAC2_REG, dac2Base | (uint32_t)v << RTC_IO_PDAC2_DAC_S); }

// ---- Core 1: the outputs ----
void loop() {
  int r = ready;
  if (r >= 0) { shown = r; ready = -1; }
  const uint8_t (*pic)[PIX] = pics[shown];
  const int dark = invertZ ? 255 : 0;
  const uint32_t pix = CPU_MHZ, gap = gapUs * CPU_MHZ;
  for (int l = 0; l < LINES; l++) {
    portDISABLE_INTERRUPTS();
    setZ(dark);
    bool dz = digitalZ;
    if (dz) REG_WRITE(invertZ ? GPIO_OUT_W1TS_REG : GPIO_OUT_W1TC_REG, 1u << PIN_ZD);
    setY(Y_TOP - (Y_TOP - Y_BOTTOM) * l / (LINES - 1));
    uint32_t t = ccount() + 10 * CPU_MHZ;     // Y settles, then the trigger pulse starts the sweep
    wait(t);
    REG_WRITE(GPIO_OUT_W1TS_REG, 1u << PIN_TRIG);
    t += 2 * CPU_MHZ; wait(t);
    REG_WRITE(GPIO_OUT_W1TC_REG, 1u << PIN_TRIG);
    if (fineSpeed) {   // stripes straight on the pin, no DAC (too slow for these)
      uint32_t h = FINE_HALF[l * 8 / LINES], end = t + PIX * CPU_MHZ;
      bool on = true;
      while ((int32_t)(end - t) > 0) {
        REG_WRITE((on != invertZ) ? GPIO_OUT_W1TS_REG : GPIO_OUT_W1TC_REG, 1u << PIN_ZD);
        on = !on; t += h; wait(t);
      }
      REG_WRITE(invertZ ? GPIO_OUT_W1TS_REG : GPIO_OUT_W1TC_REG, 1u << PIN_ZD);
      portENABLE_INTERRUPTS();
      wait(ccount() + gap);
      continue;
    }
    int last = -1;
    for (int x = 0; x < PIX; x++) {
      int z = invertZ ? 255 - pic[l][x] : pic[l][x];
      if (z != last) {                          // register writes only when the level changes
        setZ(z);
        if (dz && (z >= 128) != (last >= 128)) REG_WRITE(z >= 128 ? GPIO_OUT_W1TS_REG : GPIO_OUT_W1TC_REG, 1u << PIN_ZD);
        last = z;
      }
      t += pix; wait(t);
    }
    setZ(dark);
    if (dz) REG_WRITE(invertZ ? GPIO_OUT_W1TS_REG : GPIO_OUT_W1TC_REG, 1u << PIN_ZD);
    portENABLE_INTERRUPTS();
    wait(ccount() + gap);
  }
  frames = frames + 1;
}

// ---- Core 0: the pictures and the keys ----
static int pattern = 1;

static void draw(uint8_t (*p)[PIX], int which) {
  for (int l = 0; l < LINES; l++)
    for (int x = 0; x < PIX; x++) {
      int v = 0;
      switch (which) {
        case 1: v = (x * 16 / PIX) * 17; break;            // wedge: 16 steps, 0 to 255
        case 2: v = x * 255 / (PIX - 1); break;            // ramp
        case 3: {                                          // speed: stripes, 1 to 16 us per pixel
          int p = SPEED_US[l * 8 / LINES];
          v = (x / p) % 2 ? 0 : 255;
          break;
        }
        case 4: {                                          // a shaded ball, lit from the upper left
          // 0.05 cm per pixel across, 0.094 cm per line down (at 0.5 V/cm): radius 2 cm
          float u = (x - PIX / 2) / 40.0f, w = (LINES / 2 - l) / 21.3f, d = u * u + w * w;
          if (d < 1) {
            float h = sqrtf(1 - d), lit = -.45f * u + .55f * w + .7f * h;
            v = lit > 0 ? (int)fminf(255, 255 * lit) : 0;
            if (v < 8) v = 8;                              // the dark side stays just visible
          }
          break;
        }
      }
      p[l][x] = v;
    }
}

static void show(int which) {
  while (ready >= 0) vTaskDelay(1);   // the last picture hasn't been taken yet
  int back = 1 - shown;
  draw(pics[back], which);
  ready = back;
  pattern = which;
  static const char *names[] = { "", "grey wedge: 16 steps, left dark to right bright",
                                 "ramp: dark to bright, left to right",
                                 "speed: stripes of 1, 2, 3, 4, 6, 8, 12, 16 us per pixel, top to bottom",
                                 "shaded ball" };
  Serial.println(names[which]);
}

static void help() {
  Serial.println("\nZ input test (Y-t mode, 20 us/cm, external trigger on GPIO4). Keys:");
  Serial.println("  1  grey wedge      2  ramp      3  speed test      4  shaded ball");
  Serial.println("  5  fine speed test: stripes of 0.125 to 2 us, on/off on GPIO27 only");
  Serial.println("  i  invert Z (for a scope where high is dark)");
  Serial.println("  d  Z also as on/off on GPIO27, a strong pin (a test: is the DAC too weak for Z?)");
  Serial.println("  - / +  (or [ / ])  shorter / longer dark gap between lines (lines missing: longer)");
  Serial.println("  ?  this help");
}

static void keys(void *) {
  Serial.begin(115200);
  delay(300);
  help();
  show(1);
  uint32_t statT = millis(), statF = frames;
  for (;;) {
    while (Serial.available()) {
      char c = Serial.read();
      if (c >= '1' && c <= '4') { fineSpeed = false; show(c - '0'); }
      else if (c == '5') {
        fineSpeed = true;
        Serial.println("fine speed: on/off stripes on GPIO27, 0.125, 0.19, 0.25, 0.375, 0.5, 0.75, 1, 2 us, top to bottom");
      }
      else if (c == 'd' || c == 'D') {
        digitalZ = !digitalZ;
        Serial.printf("on/off Z on GPIO%d %s\n", PIN_ZD, digitalZ ? "on: move the Z cable there" : "off");
      }
      else if (c == 'i' || c == 'I') { invertZ = !invertZ; Serial.printf("Z: %s is dark\n", invertZ ? "high" : "low"); }
      else if ((c == '[' || c == '-') && gapUs > 10) { gapUs = gapUs - 10; Serial.printf("gap %d us\n", gapUs); }
      else if ((c == ']' || c == '+') && gapUs < 300) { gapUs = gapUs + 10; Serial.printf("gap %d us\n", gapUs); }
      else if (c == '?' || c == 'h') help();
    }
    if (millis() - statT >= 5000) {
      Serial.printf("%.1f pictures/s (%d lines of %d us + %d us gap)\n",
                    (frames - statF) * 1000.0f / (millis() - statT), LINES, PIX + 12, gapUs);
      statT = millis(); statF = frames;
    }
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

void setup() {
  pinMode(PIN_TRIG, OUTPUT);
  digitalWrite(PIN_TRIG, LOW);
  pinMode(PIN_ZD, OUTPUT);
  digitalWrite(PIN_ZD, LOW);
  // dacWrite powers the DAC pads; after that the loop writes the value field directly
  dacWrite(25, 0); dacWrite(26, 128);
  dac1Base = READ_PERI_REG(RTC_IO_PAD_DAC1_REG) & ~(RTC_IO_PDAC1_DAC << RTC_IO_PDAC1_DAC_S);
  dac2Base = READ_PERI_REG(RTC_IO_PAD_DAC2_REG) & ~(RTC_IO_PDAC2_DAC << RTC_IO_PDAC2_DAC_S);
  xTaskCreatePinnedToCore(keys, "keys", 6144, nullptr, 2, nullptr, 0);
}
