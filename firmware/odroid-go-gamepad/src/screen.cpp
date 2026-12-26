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
//   M<label>\t<value>    a line of the clock's menu; N the chosen one, E the chosen one whose
//                        value left/right change. A card with them is the menu: the header, then
//                        the lines as a list in two columns (it scrolls to the chosen one)
// While a file goes to the clock (screenTransfer) the task draws how far it is, five times a second and only what changed
// since; a game's hides the card until 1.5 s after its end.
// The fonts have ASCII only: umlauts become ae, oe, ue, other accented letters their base letter.
//
// After the text the card may carry the scene's picture: a 0 byte, the number of shapes (u16), then
// each shape as int16 cx, cy, rx, ry (picture units times 8192) and u8 mux, mask: what one orbit of
// the circle generator draws (firmware/common/scope, scope_orbit_shape; the clock sends a windowed
// line as the plain line it lights, mask 0xFF). With a picture, the left
// of the screen is the tube (its edge at 1.3 picture units) and the card a column on the right.

#include "screen.h"
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>

// ODROID-GO: the display on the VSPI bus, shared with the SD card (CS 22, kept inactive)
constexpr int PIN_TFT_CS = 5, PIN_TFT_DC = 21, PIN_SD_CS = 22, PIN_BACKLIGHT = 14;
// Memory access control for the GO's panel: landscape (row/column exchange 0x20), BGR colour order
// (0x08), mirrored on both axes (0x40 horizontal, 0x80 vertical) for the way the panel is mounted.
constexpr uint8_t MADCTL = 0xE8;
constexpr uint32_t SCREEN_ON_MS = 30000, FADE_MS = 600;
constexpr uint8_t FULL = 200;               // backlight, of 255
constexpr size_t TEXT_MAX = 1024;          // the card's text, and the picture after it:
constexpr size_t CARD_MAX = TEXT_MAX + 3 + 10 * 2048;   // as many shapes as the clock's display list

static Adafruit_ILI9341 tft(PIN_TFT_CS, PIN_TFT_DC);

// colours (RGB565): a phosphor green to match the tube, greys for the rest
static constexpr uint16_t BG = 0x0000, GREEN = 0x3FE8, AMBER = 0xFD20, RED = 0xF8A2,
                          GREY = 0x8410, WHITE = 0xFFFF, LINE = 0x2945;

// Two buffers on the heap: the newest card (under the mutex) and the one being drawn, swapped
static SemaphoreHandle_t lock;
static uint8_t *pending, *drawing;
static size_t pendingLen;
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
    if ((cp >= 0x20 && cp < 0x7F) || cp == '\t') { out += (char)cp; continue; }   // the tab parts label and value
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

// ---------------------------------------------------------------- the picture
static int16_t s16(const uint8_t *p) { return (int16_t)(p[0] | p[1] << 8); }

// The shapes in a square of size px at x0, y0: the tube's edge at 1.3 picture units, its rim drawn
static void drawPicture(const uint8_t *p, int n, int x0, int y0, int size) {
  const float half = size / 2.0f, scale = (half - 2) / 1.3f;
  const float mx = x0 + half, my = y0 + half;
  tft.drawCircle(mx, my, half - 1, LINE);
  tft.startWrite();
  for (int i = 0; i < n; i++, p += 10) {
    const float cx = s16(p) / 8192.0f, cy = s16(p + 2) / 8192.0f;
    const float rx = s16(p + 4) / 8192.0f, ry = s16(p + 6) / 8192.0f;
    const uint8_t mux = p[8], mask = p[9];
    auto X = [&](float x) { return (int16_t)lroundf(mx + x * scale); };
    auto Y = [&](float y) { return (int16_t)lroundf(my - y * scale); };
    if (mux != 0 && mask == 0xFF) {          // a line: out and back over the whole orbit
      const float s = mux == 1 ? 1 : mux == 2 ? -1 : 0;
      tft.writeLine(X(cx - rx), Y(cy - ry * s), X(cx + rx), Y(cy + ry * s), GREEN);
      continue;
    }
    // octant k from phase k * 45 degrees: x = cx - rx cos, y = cy + ry (sin, -cos, cos, 0)
    const float rmax = fmaxf(rx, ry) * scale;
    const int steps = constrain((int)(rmax * 0.785f / 3), 1, 12);
    for (int k = 0; k < 8; k++) {
      if (!(mask >> k & 1)) continue;
      int16_t px = 0, py = 0;
      for (int j = 0; j <= steps; j++) {
        const float phi = (k + (float)j / steps) * 0.785398f, c = cosf(phi), sn = sinf(phi);
        const float yy = mux == 0 ? sn : mux == 1 ? -c : mux == 2 ? c : 0;
        const int16_t qx = X(cx - rx * c), qy = Y(cy + ry * yy);
        if (j) tft.writeLine(px, py, qx, qy, GREEN);
        px = qx;
        py = qy;
      }
    }
  }
  tft.endWrite();
}

// ---------------------------------------------------------------- the menu
// The lines M, N and E as a list below the header, the chosen one on a green bar; the values in a
// second column, as on the clock, between arrowheads where left/right change them. Centred on the
// chosen one when they don't all fit, a small arrowhead where more are. From one menu card to the
// next (same header and hints) only the rows that changed are drawn again: no flicker.
static String shownRows[16];
static int shownN;                          // rows on screen; 0: no menu shown

static bool isMenuLine(const String &l) { return l.length() && (l[0] == 'M' || l[0] == 'N' || l[0] == 'E'); }

static void drawMenu(const String *lines, int n, int bodyEnd, bool partial) {
  const int M = 8, W = 320 - 2 * M, TOP = 22, PITCH = 20, BAR = W - 10;
  int idx[24], count = 0, sel = 0;
  for (int i = 0; i < n; i++) {
    if (!isMenuLine(lines[i])) continue;
    if (lines[i][0] != 'M') sel = count;
    idx[count++] = i;
  }
  int rows = (bodyEnd - TOP) / PITCH;
  if (rows > 16) rows = 16;
  int top = sel - rows / 2;
  if (top > count - rows) top = count - rows;
  if (top < 0) top = 0;
  tft.setFont(&FreeSans9pt7b);
  // the value column: right of the longest label that has a value
  int col = 0;
  for (int k = 0; k < count; k++) {
    const String &s = lines[idx[k]];
    const int tab = s.indexOf('\t');
    if (tab >= 0 && tab + 1 < (int)s.length()) col = max(col, textWidth(s.substring(1, tab)));
  }
  col = M + col + 26;
  for (int r = 0; r < rows; r++) {
    const String key = top + r < count ? lines[idx[top + r]] : String("");
    if (partial && r < shownN && key == shownRows[r]) continue;
    shownRows[r] = key;
    const int y = TOP + r * PITCH;
    const bool chosen = key.length() && key[0] != 'M';
    tft.fillRect(M - 4, y, BAR, PITCH - 1, chosen ? GREEN : BG);
    if (!key.length()) continue;
    const String s = key.substring(1);
    const int tab = s.indexOf('\t');
    const String label = tab >= 0 ? s.substring(0, tab) : s, value = tab >= 0 ? s.substring(tab + 1) : String("");
    tft.setTextColor(chosen ? BG : WHITE);
    tft.setCursor(M, y + 14);               // a GFX font's cursor is its baseline
    tft.print(label);
    if (!value.length()) continue;
    tft.setTextColor(chosen ? BG : GREEN);
    tft.setCursor(col, y + 14);
    tft.print(value);
    if (key[0] == 'E') {                    // left/right change it
      const int c = y + PITCH / 2 - 1, x2 = col + textWidth(value) + 7;
      tft.fillTriangle(col - 6, c - 5, col - 6, c + 5, col - 12, c, BG);
      tft.fillTriangle(x2, c - 5, x2, c + 5, x2 + 6, c, BG);
    }
  }
  shownN = rows;
  const int ax = 320 - M - 4;               // more above, more below
  tft.fillRect(ax - 5, TOP, 11, rows * PITCH, BG);
  if (top > 0) tft.fillTriangle(ax - 4, TOP + 8, ax + 4, TOP + 8, ax, TOP + 2, GREY);
  if (top + rows < count) {
    const int yb = TOP + rows * PITCH - 3;
    tft.fillTriangle(ax - 4, yb - 8, ax + 4, yb - 8, ax, yb - 2, GREY);
  }
  tft.setFont(nullptr);
}

// ---------------------------------------------------------------- the card
static void drawCard(const uint8_t *card, size_t len) {
  const int M = 8;
  int W = 320 - 2 * M;
  // the text up to the 0 byte, then the picture
  const size_t textLen = strnlen((const char *)card, len);
  const uint8_t *pic = nullptr;
  int shapes = 0;
  if (textLen + 3 <= len) {
    shapes = card[textLen + 1] | card[textLen + 2] << 8;
    if (textLen + 3 + 10 * (size_t)shapes <= len) pic = card + textLen + 3;
    else shapes = 0;
  }
  // the hints first: they fix where the body has to end
  String lines[24];
  int n = 0;
  for (const char *p = (const char *)card, *end = p + textLen; p < end && n < 24;) {
    const char *e = (const char *)memchr(p, '\n', end - p);
    size_t l = e ? (size_t)(e - p) : (size_t)(end - p);
    toAscii(p, l, lines[n++]);
    p += l + (e ? 1 : 0);
  }
  tft.setTextWrap(false);
  // the menu again with the same header and hints: only its rows that changed
  static String shownFrame;
  bool menu = false;
  String frame;
  for (int i = 0; i < n; i++) {
    if (isMenuLine(lines[i])) menu = true;
    else frame += lines[i] + "\n";
  }
  int hints = 0;
  for (int i = 0; i < n; i++) if (lines[i].startsWith("H")) hints++;
  const int bodyEnd = 240 - 6 - hints * 12 - (hints ? 6 : 0);
  if (menu && shownN && frame == shownFrame) {
    drawMenu(lines, n, bodyEnd, true);
    return;
  }
  shownN = 0;
  shownFrame = menu ? frame : String("");
  tft.fillScreen(BG);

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
  if (menu) {
    for (int i = 0; i < n; i++) {
      if (!lines[i].startsWith("K")) continue;
      tft.setFont(nullptr);
      tft.setTextColor(GREY);
      tft.setCursor(M, 6);
      tft.print(lines[i].substring(1));
      break;
    }
    drawMenu(lines, n, bodyEnd, false);
    return;
  }
  if (pic) {
    // the tube on the left, as high as the hints leave room for; the card in a column beside it
    const int size = hints ? bodyEnd - 2 : 240;
    drawPicture(pic, shapes, 0, (bodyEnd - size) / 2, size);
    const int x = size + 6;
    W = 320 - x - 4;
    int y = 22;
    tft.setFont(nullptr);
    for (int i = 0; i < n; i++) {
      const String &l = lines[i];
      if (l.length() < 1) continue;
      const String s = l.substring(1);
      switch (l[0]) {
        case 'K':
          tft.setFont(nullptr);
          tft.setTextColor(GREY);
          wrapped(s, x, &y, W, 10, 2, bodyEnd - 8);
          y += 4;
          break;
        case 'T':
          tft.setFont(&FreeSansBold9pt7b);
          tft.setTextColor(GREEN);
          y += 13;                            // a GFX font's cursor is its baseline
          wrapped(s, x, &y, W, 18, 3, bodyEnd);
          y += -13 + 4;
          break;
        case 'S':
        case 'X':
          tft.setFont(nullptr);
          tft.setTextColor(WHITE);
          wrapped(s, x, &y, W, 10, l[0] == 'S' ? 3 : 8, bodyEnd - 8);
          y += 4;
          break;
        case 'L': {
          const int tab = s.indexOf('\t');
          tft.setFont(nullptr);
          tft.setTextColor(GREY);
          wrapped(tab >= 0 ? s.substring(0, tab) : s, x, &y, W, 10, 1, bodyEnd - 8);
          tft.setTextColor(WHITE);
          if (tab >= 0) wrapped(s.substring(tab + 1), x, &y, W, 10, 2, bodyEnd - 8);
          y += 3;
          break;
        }
      }
    }
    return;
  }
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

// ---------------------------------------------------------------- a file on its way
static struct Transfer { char name[20]; bool out, on; uint32_t done, size, from, end; } trans;   // under the lock
constexpr uint32_t TRANS_EVERY = 200, SMALL_MS = 600, LARGE_MS = 1500;   // how long it stays after its end

static void arrow(int x, int y, int s, bool out, uint16_t c) {   // up: away; down: onto the card
  const int tip = out ? y : y + 2 * s, base = out ? y + s : y + s;
  tft.fillTriangle(x, base, x + 2 * s, base, x + s, tip, c);
  tft.fillRect(x + s - s / 3, out ? y + s : y, 2 * (s / 3) + 1, s + 1, c);
}
constexpr int BAR_X = 214, BAR_W = 46;                 // the small bar, left of the battery
static void drawSmall(const Transfer &t) {
  arrow(BAR_X - 14, 5, 5, t.out, GREEN);
  tft.drawRect(BAR_X, 6, BAR_W, 8, GREY);
  const int w = t.size ? (int)((uint64_t)(BAR_W - 4) * t.done / t.size) : 0;
  tft.fillRect(BAR_X + 2, 8, w, 4, GREEN);
  tft.fillRect(BAR_X + 2 + w, 8, BAR_W - 4 - w, 4, BG);
}
static void wipeSmall() { tft.fillRect(BAR_X - 14, 4, BAR_W + 14, 13, BG); }
static void drawLarge(const Transfer &t, bool fresh) {
  const int X = 24, Y = 136, W = 272, H = 20;
  static int was;
  if (fresh) {
    was = 0;
    shownN = 0;                                   // the menu, if there was one, is gone
    tft.fillScreen(BG);
    drawBattery(battery);
    tft.setFont(nullptr);
    tft.setTextColor(GREY);
    tft.setCursor(8, 6);
    tft.print(t.out ? "SD CARD > CLOCK" : "MAC > SD CARD");
    tft.setFont(&FreeSansBold12pt7b);
    tft.setTextColor(GREEN);
    tft.setCursor((320 - textWidth(t.name)) / 2, 84);
    tft.print(t.name);
    arrow(152, 98, 8, t.out, WHITE);
    tft.drawRect(X, Y, W, H, GREY);
  }
  const int w = t.size ? (int)((uint64_t)(W - 6) * t.done / t.size) : 0;
  if (w > was) tft.fillRect(X + 3 + was, Y + 3, w - was, H - 6, GREEN);
  was = w;
  char s[40];
  const uint32_t ms = (t.on ? millis() : t.end) - t.from;
  snprintf(s, sizeof s, "%4lu of %lu KB   %3lu KB/s  ", (unsigned long)(t.done / 1024), (unsigned long)(t.size / 1024),
           (unsigned long)(ms ? (uint64_t)t.done * 1000 / 1024 / ms : 0));
  tft.setFont(nullptr);
  tft.setTextColor(WHITE, BG);                    // over the old number
  tft.setCursor(X + 60, Y + H + 12);
  tft.print(s);
}

// ---------------------------------------------------------------- a line that says what is wrong
static char notice[56];                         // under the lock
static bool noticeNew;
static void drawNotice(const char *s) {
  tft.fillRect(0, 226, 320, 14, RED);
  tft.setFont(nullptr);
  tft.setTextColor(WHITE);
  tft.setCursor((320 - 6 * (int)strlen(s)) / 2, 229);
  tft.print(s);
}

// ---------------------------------------------------------------- the task
static void screenTask(void *) {
  uint8_t bright = 0;
  uint32_t litAt = 0;
  bool lit = false;
  enum { NONE, SMALL, LARGE } shows = NONE;       // of a file on its way
  char title[sizeof trans.name] = "";
  uint32_t transAt = 0, cardLen = 0;
  bool due = false;                               // the card waits behind a large one
  for (;;) {
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(20));
    bool draw = false;
    size_t len = 0;
    xSemaphoreTake(lock, portMAX_DELAY);
    if (havePending) {
      std::swap(pending, drawing);
      len = pendingLen;
      havePending = false;
      draw = true;
    }
    const Transfer t = trans;
    char wrong[sizeof notice];
    strcpy(wrong, notice);
    const bool other = noticeNew;
    noticeNew = false;
    xSemaphoreGive(lock);
    const uint32_t t1 = millis();
    if (draw) cardLen = len;
    const bool goes = t.on || (t.end && t1 - t.end < (t.name[0] ? LARGE_MS : SMALL_MS));
    const auto will = !goes ? NONE : t.name[0] ? LARGE : SMALL;
    if (shows == LARGE && will != LARGE && cardLen) due = true;
    if (will == LARGE && draw) { due = true; draw = false; }
    if (will != LARGE && due) { draw = true; due = false; len = cardLen; shownN = 0; }
    if (other && !draw && will != LARGE && cardLen) { draw = true; len = cardLen; shownN = 0; }   // the card anew, with it or without
    if (will == LARGE || (other && wrong[0])) wakeRequest = true;
    if (draw) {
      const uint32_t t0 = millis();
      drawCard(drawing, len);
      if (wrong[0]) drawNotice(wrong);
      Serial.printf("screen: card of %u bytes drawn in %lu ms\n", (unsigned)len, (unsigned long)(millis() - t0));
    }
    if (will == NONE && shows == SMALL && !draw) wipeSmall();
    if (will != NONE && (will != shows || draw || t1 - transAt >= TRANS_EVERY)) {
      const bool fresh = will != shows || strcmp(title, t.name);
      transAt = t1;
      strcpy(title, t.name);
      if (will == LARGE) drawLarge(t, fresh);
      else drawSmall(t);
    }
    shows = will;
    const uint32_t now = millis();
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
  lock = xSemaphoreCreateMutex();
  pending = (uint8_t *)malloc(CARD_MAX + 1);
  drawing = (uint8_t *)malloc(CARD_MAX + 1);
  // core 1 with the loop, priority 0 (the loop has 1): it draws only while the loop sleeps
  xTaskCreatePinnedToCore(screenTask, "screen", 6144, nullptr, 0, &task, 1);
}

void screenCard(const uint8_t *data, size_t len) {
  if (!lock || !pending) return;
  if (len > CARD_MAX) len = CARD_MAX;
  xSemaphoreTake(lock, portMAX_DELAY);
  memcpy(pending, data, len);
  pending[len] = 0;
  pendingLen = len;
  havePending = true;
  xSemaphoreGive(lock);
  if (task) xTaskNotifyGive(task);
}

void screenLocal(const char *text) { screenCard((const uint8_t *)text, strlen(text)); }

void screenTransfer(const char *name, bool out, uint32_t done, uint32_t size) {
  if (!lock) return;
  xSemaphoreTake(lock, portMAX_DELAY);
  if (!trans.on || done < trans.done || strcmp(trans.name, name)) trans.from = millis();
  strlcpy(trans.name, name, sizeof trans.name);
  trans.out = out;
  trans.done = done;
  trans.size = size;
  trans.on = true;
  xSemaphoreGive(lock);
}
void screenTransferEnd() {
  if (!lock) return;
  xSemaphoreTake(lock, portMAX_DELAY);
  if (trans.on) trans.end = millis() | 1;
  trans.on = false;
  xSemaphoreGive(lock);
}
void screenNotice(const char *text) {
  if (!lock) return;
  xSemaphoreTake(lock, portMAX_DELAY);
  if (strcmp(notice, text)) {
    strlcpy(notice, text, sizeof notice);
    noticeNew = true;
  }
  xSemaphoreGive(lock);
}
bool screenTransfers() { return trans.on; }

void screenWake() {
  wakeRequest = true;
  if (task) xTaskNotifyGive(task);
}

void screenBattery(uint8_t percent) { battery = percent; }
