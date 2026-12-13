// The ODROID-GO's 320 x 240 ILI9341 display shows a card from the clock: what the scene is (the
// SID tune and its song, the game and how to play it, the clock face). The clock sends a card when
// its scene changes; the card is drawn once, by a task of its own on core 1 below the loop's
// priority, so the 1 kHz input polling and the reports never wait for the display. The backlight
// stays on for SCREEN_ON_MS after a new card or the Volume button, then fades out.
//
// A card is UTF-8 text, one item per line, its first character says what it is:
//   K<text>              the small header, top left ("SID TUNES  3/41")
//   T<text>              the title, large and green (up to two lines)
//   S<text>              the subtitle (the author)
//   L<label>\t<value>    a label and its value
//   X<text>              a paragraph (wrapped)
//   H<text>              a hint at the bottom (how to play); several stack upwards
// The fonts have ASCII only: umlauts become ae, oe, ue, other accented letters their base letter.

#include "screen.h"
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>

// ODROID-GO: the display on the VSPI bus, shared with the SD card (CS 22, kept inactive)
constexpr int PIN_TFT_CS = 5, PIN_TFT_DC = 21, PIN_SD_CS = 22, PIN_BACKLIGHT = 14;
// Memory access control for the GO's panel: landscape (row/column exchange 0x20), BGR colour order
// (0x08), mirrored on both axes (0x40 horizontal, 0x80 vertical) for the way the panel is mounted.
constexpr uint8_t MADCTL = 0xE8;
constexpr uint32_t SCREEN_ON_MS = 30000, FADE_MS = 600;
constexpr uint8_t FULL = 200;               // backlight, of 255
constexpr size_t CARD_MAX = 1024;

static Adafruit_ILI9341 tft(PIN_TFT_CS, PIN_TFT_DC);

// colours (RGB565): a phosphor green to match the tube, greys for the rest
static constexpr uint16_t BG = 0x0000, GREEN = 0x3FE8, AMBER = 0xFD20, RED = 0xF8A2,
                          GREY = 0x8410, WHITE = 0xFFFF, LINE = 0x2945;

static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
static char pending[CARD_MAX + 1];          // the newest card, under lock
static bool havePending;
static volatile bool wakeRequest;
static volatile uint8_t battery = 100;
static TaskHandle_t task;

// ---------------------------------------------------------------- text
// UTF-8 to the fonts' ASCII
static void toAscii(const char *s, size_t n, String &out) {
  out = "";
  for (size_t i = 0; i < n;) {
    uint8_t c = s[i];
    uint32_t cp = c;
    int len = 1;
    if (c >= 0xF0) { len = 4; cp = c & 0x07; }
    else if (c >= 0xE0) { len = 3; cp = c & 0x0F; }
    else if (c >= 0xC0) { len = 2; cp = c & 0x1F; }
    for (int k = 1; k < len && i + k < n; k++) cp = cp << 6 | (s[i + k] & 0x3F);
    i += len;
    if (cp >= 0x20 && cp < 0x7F) { out += (char)cp; continue; }
    switch (cp) {
      case 0xC4: out += "Ae"; break;  case 0xD6: out += "Oe"; break;  case 0xDC: out += "Ue"; break;
      case 0xE4: out += "ae"; break;  case 0xF6: out += "oe"; break;  case 0xFC: out += "ue"; break;
      case 0xDF: out += "ss"; break;  case 0xA9: out += "(C)"; break; case 0xB7: case 0x2022: out += '-'; break;
      case 0x2013: case 0x2014: out += '-'; break;
      case 0x2018: case 0x2019: out += '\''; break;
      case 0x201C: case 0x201D: case 0x201E: out += '"'; break;
      case 0x2026: out += "..."; break;
      default: {
        // Latin-1 letters with accents: their base letter
        static const char *lat = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYPsaaaaaaaceeeeiiiidnooooo/ouuuuypy";
        if (cp >= 0xC0 && cp <= 0xFF) out += lat[cp - 0xC0];
        else if (cp == '\t') out += ' ';
        else if (cp >= 0x80) out += '?';
      }
    }
  }
}

static int textWidth(const String &s) {
  int16_t x1, y1;
  uint16_t w, h;
  tft.getTextBounds(s.c_str(), 0, 0, &x1, &y1, &w, &h);
  return x1 + w;
}

// Draw s wrapped to width w from x, with the baseline of the first line at *y; at most maxLines
// (the last one cut with "..."), each lineH apart. *y ends on the next line's baseline.
static void wrapped(const String &s, int x, int *y, int w, int lineH, int maxLines, int yLimit) {
  int start = 0, lines = 0;
  const int n = s.length();
  while (start < n && lines < maxLines && *y <= yLimit) {
    while (start < n && s[start] == ' ') start++;
    if (start >= n) break;
    // the longest run of whole words that fits
    int end = start, fit = start;
    while (end < n) {
      int next = end;
      while (next < n && s[next] == ' ') next++;
      while (next < n && s[next] != ' ') next++;
      if (textWidth(s.substring(start, next)) > w) break;
      fit = end = next;
    }
    if (fit == start) {                     // one word too long: cut it
      fit = start + 1;
      while (fit < n && textWidth(s.substring(start, fit + 1)) <= w) fit++;
    }
    String line = s.substring(start, fit);
    const bool last = lines + 1 == maxLines || *y + lineH > yLimit;
    if (last && fit < n) {
      while (line.length() && textWidth(line + "...") > w) line.remove(line.length() - 1);
      line += "...";
    }
    tft.setCursor(x, *y);
    tft.print(line);
    *y += lineH;
    lines++;
    start = fit;
  }
}

static void drawBattery(uint8_t pct) {
  const int x = 284, y = 4, w = 28, h = 12;
  tft.drawRect(x, y, w, h, GREY);
  tft.fillRect(x + w, y + 3, 2, 6, GREY);
  const uint16_t c = pct > 50 ? GREEN : pct > 20 ? AMBER : RED;
  tft.fillRect(x + 2, y + 2, (w - 4) * pct / 100, h - 4, c);
}

// ---------------------------------------------------------------- the card
static void drawCard(const char *card) {
  const int M = 8, W = 320 - 2 * M;
  // the hints first: they fix where the body has to end
  String lines[24];
  int n = 0;
  for (const char *p = card; *p && n < 24;) {
    const char *e = strchr(p, '\n');
    size_t len = e ? (size_t)(e - p) : strlen(p);
    toAscii(p, len, lines[n++]);
    p += len + (e ? 1 : 0);
  }
  tft.fillScreen(BG);
  tft.setTextWrap(false);

  int hints = 0;
  for (int i = 0; i < n; i++) if (lines[i].startsWith("H")) hints++;
  const int bodyEnd = 240 - 6 - hints * 12 - (hints ? 6 : 0);
  tft.setFont(nullptr);
  tft.setTextSize(1);
  tft.setTextColor(GREY);
  int hy = 240 - 4 - hints * 12;
  if (hints) tft.drawFastHLine(M, hy - 6, W, LINE);
  for (int i = 0; i < n; i++) {
    if (!lines[i].startsWith("H")) continue;
    tft.setCursor(M, hy + 2);
    tft.print(lines[i].substring(1));
    hy += 12;
  }

  drawBattery(battery);
  int y = 6;
  for (int i = 0; i < n; i++) {
    if (!lines[i].startsWith("K")) continue;
    tft.setFont(nullptr);
    tft.setTextColor(GREY);
    tft.setCursor(M, y);
    tft.print(lines[i].substring(1));
    break;
  }

  y = 44;                                   // the first baseline of the title
  for (int i = 0; i < n; i++) {
    const String &l = lines[i];
    if (l.length() < 1) continue;
    const char t = l[0];
    const String s = l.substring(1);
    if (t == 'T') {
      tft.setFont(&FreeSansBold12pt7b);
      tft.setTextColor(GREEN);
      wrapped(s, M, &y, W, 28, 2, bodyEnd);
      y += 2;
    } else if (t == 'S') {
      tft.setFont(&FreeSans9pt7b);
      tft.setTextColor(WHITE);
      wrapped(s, M, &y, W, 21, 2, bodyEnd);
      y += 6;
    } else if (t == 'L') {
      const int tab = s.indexOf('\t') >= 0 ? s.indexOf('\t') : s.indexOf(' ');
      tft.setFont(&FreeSans9pt7b);
      tft.setTextColor(GREY);
      tft.setCursor(M, y);
      tft.print(tab >= 0 ? s.substring(0, tab) : s);
      tft.setTextColor(WHITE);
      wrapped(tab >= 0 ? s.substring(tab + 1) : String(""), M + 92, &y, W - 92, 21, 2, bodyEnd);
    } else if (t == 'X') {
      tft.setFont(&FreeSans9pt7b);
      tft.setTextColor(WHITE);
      wrapped(s, M, &y, W, 21, 8, bodyEnd);
      y += 4;
    }
  }
  tft.setFont(nullptr);
}

// ---------------------------------------------------------------- the task
static void screenTask(void *) {
  static char card[CARD_MAX + 1];
  uint8_t bright = 0;
  uint32_t litAt = 0;
  bool lit = false;
  for (;;) {
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(20));
    bool draw = false;
    portENTER_CRITICAL(&lock);
    if (havePending) {
      memcpy(card, pending, sizeof card);
      havePending = false;
      draw = true;
    }
    portEXIT_CRITICAL(&lock);
    const uint32_t now = millis();
    if (draw) {
      const uint32_t t0 = millis();
      drawCard(card);
      Serial.printf("screen: card drawn in %lu ms\n", (unsigned long)(millis() - t0));
    }
    if (draw || wakeRequest) {
      wakeRequest = false;
      lit = true;
      litAt = now;
    }
    // the backlight: full while lit, then a fade
    uint8_t want = 0;
    if (lit) {
      const uint32_t on = now - litAt;
      if (on < SCREEN_ON_MS) want = FULL;
      else if (on < SCREEN_ON_MS + FADE_MS) want = FULL - FULL * (on - SCREEN_ON_MS) / FADE_MS;
      else lit = false;
    }
    if (want != bright) ledcWrite(PIN_BACKLIGHT, want);
    bright = want;
  }
}

// ---------------------------------------------------------------- public
void screenBegin() {
  pinMode(PIN_SD_CS, OUTPUT);
  digitalWrite(PIN_SD_CS, HIGH);            // SD card off the shared bus
  ledcAttach(PIN_BACKLIGHT, 12000, 8);
  ledcWrite(PIN_BACKLIGHT, 0);
  tft.begin(40000000);
  tft.setRotation(1);                       // 320 x 240 for the GFX library...
  uint8_t madctl = MADCTL;
  tft.sendCommand(ILI9341_MADCTL, &madctl, 1);   // ...and the GO panel's own orientation
  tft.fillScreen(BG);
  // core 1 with the loop, priority 0 (the loop has 1): it draws only while the loop sleeps
  xTaskCreatePinnedToCore(screenTask, "screen", 6144, nullptr, 0, &task, 1);
}

void screenCard(const char *text, size_t len) {
  if (len > CARD_MAX) len = CARD_MAX;
  portENTER_CRITICAL(&lock);
  memcpy(pending, text, len);
  pending[len] = 0;
  havePending = true;
  portEXIT_CRITICAL(&lock);
  if (task) xTaskNotifyGive(task);
}

void screenLocal(const char *text) { screenCard(text, strlen(text)); }

void screenWake() {
  wakeRequest = true;
  if (task) xTaskNotifyGive(task);
}

void screenBattery(uint8_t percent) { battery = percent; }
