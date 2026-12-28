// The pad as the clock's file server (../../common/pad/padlink.h has what the two say to each other).
//
// The clock asks over Bluetooth and lends its Wi-Fi login. The pad joins with it, answers with its address and serves
// the folder /scope-clock on its SD card the way controller/tools/serve.py does: GET for the lists (/games.txt), the files
// (/games/<crc32>) and what the clock keeps (/state/<name>), PUT for that. After IDLE_MS without a request the Wi-Fi goes
// off and the login is forgotten; it is never stored. The Mac fills the card through this, too (controller/tools/pad_files.py):
// PUT and DELETE of the lists and files, signed with the key, since what lies there may end up in the clock's flash.
//
// All of it in one task on core 0, below the radio's; the buttons are read on core 1. Wi-Fi and Bluetooth share the
// radio, so while a file goes out the buttons' reports may come later.

#include "files.h"

#include <Arduino.h>
#include <SD.h>
#include <SPI.h>
#include <WiFi.h>
#include "lwip/api.h"
extern "C" {              // (one function in it has no C++ guard)
#include "lwip/priv/sockets_priv.h"
}
#include "lwip/tcp.h"
#include "lwip/tcpip.h"
#include "padlink.h"
#include "screen.h"

constexpr int PIN_SD_CS = 22;
constexpr uint32_t LOOK_MS = 60000;                     // the card looked at while nobody asks: when it is lost
constexpr uint32_t JOIN_MS = 12000, IDLE_MS = 2 * 60 * 1000, QUIET_MS = 6000;
constexpr size_t BLOCK = 8192, STATE_MAX = 4096;
static const char ROOT[] = "/scope-clock";

struct Ask {
  uint8_t nonce[PADLINK_NONCE];
  char ssid[PADLINK_SSID], pass[PADLINK_PASS];
};

static NimBLECharacteristic *chan;
static QueueHandle_t asks;
static WiFiServer server(PADLINK_PORT);
static bool mounted;
static volatile bool on;
static char joined[PADLINK_SSID];
static uint32_t lastUse;
static uint8_t *buf;

bool filesOn() { return on; }

// ---------------------------------------------------------------- the card
// It stopped answering now and then (2026-12-27), and only switching the pad off and on brought it back. So: what was done
// last, what it says to a CMD0 of our own, and a try to free it from a transfer it may be stuck in, which SD.begin() doesn't
static const char *doing = "the start";
static uint32_t cardOk;                                 // when it last answered
static bool hadCard;                                    // since the pad was switched on
static uint32_t losses;

// The bus is ours meanwhile (SPI.beginTransaction holds its lock against the display). Its answer to CMD0: 01 it is
// there; FF nothing pulls the line; 00 something holds it low
static uint8_t wake() {
  static const uint8_t stop[] = {0x4C, 0, 0, 0, 0, 0x61}, reset[] = {0x40, 0, 0, 0, 0, 0x95};
  uint8_t r = 0xFF;

  SPI.beginTransaction(SPISettings(400000, MSBFIRST, SPI_MODE0));
  digitalWrite(PIN_SD_CS, LOW);
  for (int i = 0; i < 600; i++) SPI.transfer(0xFF);     // the rest of a block it is sending
  for (uint8_t b : stop) SPI.transfer(b);               // the end of reading several
  for (int i = 0; i < 16; i++) SPI.transfer(0xFF);
  SPI.transfer(0xFD);                                   // the end of writing several
  for (const uint32_t t = millis(); millis() - t < 500;) if (SPI.transfer(0xFF) == 0xFF) break;   // busy
  digitalWrite(PIN_SD_CS, HIGH);
  for (int i = 0; i < 32; i++) SPI.transfer(0xFF);
  digitalWrite(PIN_SD_CS, LOW);
  for (uint8_t b : reset) SPI.transfer(b);
  for (int i = 0; i < 10 && (r & 0x80); i++) r = SPI.transfer(0xFF);
  digitalWrite(PIN_SD_CS, HIGH);
  SPI.transfer(0xFF);                                   // it lets go of the line with a clock
  SPI.endTransaction();
  return r;
}

static bool card() {
  if (mounted && SD.exists(ROOT)) { cardOk = millis(); return true; }   // (it may have been taken out)
  const uint32_t t0 = millis();
  if (mounted) {
    losses++;
    Serial.printf("files: SD card lost (%lu.), at: %s; it answered %lu s ago; Wi-Fi %s\n", (unsigned long)losses, doing,
                  (unsigned long)((t0 - cardOk) / 1000), on ? "on" : "off");
    SD.end();
  }
  uint8_t said = 0x01;
  int hz = 20000000;
  mounted = SD.begin(PIN_SD_CS, SPI, hz);
  for (int k = 0; k < 2 && !mounted; k++) {             // some 4 s in all: the clock waits for 9
    said = wake();
    hz = k ? 1000000 : 4000000;
    mounted = SD.begin(PIN_SD_CS, SPI, hz);
  }
  if (!mounted) {
    digitalWrite(PIN_SD_CS, HIGH);
    Serial.printf("files: SD card: none after %lu ms, it says %02X; %u KB of RAM free, %u in one piece\n", (unsigned long)(millis() - t0),
                  said, (unsigned)(ESP.getFreeHeap() / 1024), (unsigned)(ESP.getMaxAllocHeap() / 1024));
    if (hadCard) {                                      // (a pad without a card says nothing)
      char s[56];
      snprintf(s, sizeof s, "SD CARD NOT ANSWERING: SWITCH OFF AND ON  (%02X)", said);
      screenNotice(s);
    }
    return false;
  }
  hadCard = true;
  cardOk = millis();
  screenNotice("");
  if (!SD.exists(ROOT)) SD.mkdir(ROOT);
  Serial.printf("files: SD card, %llu MB, at %d MHz, after %lu ms\n", SD.cardSize() / 1048576, hz / 1000000, (unsigned long)(millis() - t0));
  return SD.exists(ROOT);
}

// ---------------------------------------------------------------- HTTP
static bool hexName(const char *s) {
  int n = 0;
  for (; isdigit(*s) || (*s >= 'a' && *s <= 'f'); s++) n++;
  return n == 8 && !*s;
}
enum Kind { NOTHING, LIST, FILE_OF, STATE };
// /games.txt, /games/0123abcd, /state/kart: nothing else is served or stored
static Kind kindOf(const char *p) {
  if (*p++ != '/') return NOTHING;
  int n = 0;
  while (islower(p[n])) n++;
  if (!n || n > 12) return NOTHING;
  if (!strcmp(p + n, ".txt")) return LIST;
  if (p[n] != '/') return NOTHING;
  if (n == 5 && !strncmp(p, "state", 5)) {
    const char *s = p + 6;
    const size_t l = strspn(s, "abcdefghijklmnopqrstuvwxyz0123456789-");
    return l && l <= 32 && !s[l] ? STATE : NOTHING;
  }
  return hexName(p + n + 1) ? FILE_OF : NOTHING;
}

static bool line(WiFiClient &c, char *s, size_t max) {
  size_t n = 0;
  for (const uint32_t t = millis(); millis() - t < QUIET_MS;) {
    const int ch = c.read();
    if (ch < 0) {
      if (!c.connected()) return false;
      delay(1);
      continue;
    }
    if (ch == '\n') { s[n] = 0; return true; }
    if (ch != '\r' && n < max - 1) s[n++] = (char)ch;
  }
  return false;
}
static void answer(WiFiClient &c, int code) {
  c.printf("HTTP/1.0 %d %s\r\nContent-Length: 0\r\nConnection: close\r\n\r\n", code, code < 300 ? "OK" : "no");
}

static uint32_t crcOf(uint32_t crc, const uint8_t *d, size_t n) {
  static uint32_t t[256];
  if (!t[1])
    for (uint32_t i = 0; i < 256; i++) {
      uint32_t v = i;
      for (int k = 0; k < 8; k++) v = v & 1 ? v >> 1 ^ 0xEDB88320u : v >> 1;
      t[i] = v;
    }
  crc = ~crc;
  while (n--) crc = t[(crc ^ *d++) & 255] ^ crc >> 8;
  return ~crc;
}
// The Mac's: HMAC of "PUT /games/0123abcd <bytes> <crc32>", 16 bytes as hex
static bool isSigned(const char *what, const char *path, uint32_t size, uint32_t crc, const char *sign) {
  char text[96], hex[33];
  uint8_t mac[32];
  const int n = snprintf(text, sizeof text, "%s %s %lu %08lx", what, path, (unsigned long)size, (unsigned long)crc);
  padlink_hmac(text, n, mac);
  for (int i = 0; i < 16; i++) snprintf(hex + 2 * i, 3, "%02x", mac[i]);
  return !strcmp(hex, sign);
}

// What the screen calls a large file: its program's name, from the list. "": a small one
static const char *title(const char *path, size_t size) {
  if (size < 300000) return "";
  File f = SD.open(String(ROOT) + "/games.txt");
  static char found[20];
  strcpy(found, "PROGRAM");
  while (f && f.available()) {
    const String l = f.readStringUntil('\n');
    if (l.indexOf(strrchr(path, '/') + 1) < 0) continue;
    const int at = l.indexOf("firmware/") + 9, sum = l.indexOf(' ', at), title = l.indexOf(' ', sum + 1);
    if (at < 9 || sum < 0) continue;
    const String name = title > 0 ? l.substring(title + 1) : l.substring(at, sum);     // "firmware/JACK <sha256> JACK IN THE DARK"
    snprintf(found, sizeof found, "%s", name == "CLOCK" ? "THE CLOCK" : name.c_str());
  }
  if (f) f.close();
  return found;
}

// More on its way at once: the Arduino's lwIP is built with a send buffer of 5.7 KB, and beside Bluetooth a round trip
// takes some 45 ms, so that made 138 KB/s, with this 270. The limit is just a number in the connection
constexpr int SEND_MORE = 2 * TCP_SND_BUF;
static void widen(void *fd) {
  const lwip_sock *s = lwip_socket_dbg_get_socket((int)(intptr_t)fd);
  if (s && s->conn && s->conn->pcb.tcp) s->conn->pcb.tcp->snd_buf += SEND_MORE;
}
static void get(WiFiClient &c, const char *path, Kind k) {
  String name = String(ROOT) + path;
  if (k == STATE && !SD.exists(name) && SD.exists(name + "-old")) name += "-old";     // a power cut between the two renames
  File f = SD.open(name);
  if (!f || f.isDirectory()) return answer(c, card() ? 404 : 503);
  const size_t size = f.size();
  c.printf("HTTP/1.0 200 OK\r\nContent-Length: %u\r\nConnection: close\r\n\r\n", (unsigned)size);
  if (size > TCP_SND_BUF) tcpip_callback(widen, (void *)(intptr_t)c.fd());
  const char *const called = title(path, size);
  const uint32_t t0 = millis();
  size_t done = 0;
  while (done < size) {
    screenTransfer(called, true, done, size);
    const size_t n = f.read(buf, BLOCK);
    if (!n || c.write(buf, n) != n) break;              // write waits until it has gone into TCP's queue
    done += n;
    lastUse = millis();
  }
  f.close();
  if (done == size) screenTransfer(called, true, done, size);
  screenTransferEnd();
  const uint32_t ms = millis() - t0;
  if (size > 100000 || done < size)
    Serial.printf("files: %s, %u of %u bytes, %lu KB/s\n", path, (unsigned)done, (unsigned)size, (unsigned long)(done / 1.024 / (ms ? ms : 1)));
}

static void put(WiFiClient &c, const char *path, Kind k, uint32_t size, uint32_t crc, const char *sign) {
  if (k == STATE ? size > STATE_MAX : !isSigned("PUT", path, size, crc, sign)) return answer(c, k == STATE ? 413 : 403);
  const String name = String(ROOT) + path, fresh = name + ".new", old = name + "-old";
  const String folder = name.substring(0, name.lastIndexOf('/'));
  if (!SD.exists(folder)) SD.mkdir(folder);
  File f = SD.open(fresh, FILE_WRITE);
  if (!f) return answer(c, card() ? 507 : 503);
  const char *const called = title(path, size);
  uint32_t done = 0, is = 0;
  for (uint32_t t = millis(); done < size && millis() - t < QUIET_MS;) {
    const int n = c.read(buf, min((size_t)(size - done), BLOCK));
    if (n <= 0) {
      if (!c.connected() && !c.available()) break;
      delay(1);
      continue;
    }
    if (f.write(buf, n) != (size_t)n) break;
    is = crcOf(is, buf, n);
    done += n;
    lastUse = t = millis();
    screenTransfer(called, false, done, size);
  }
  f.close();
  screenTransferEnd();
  if (done < size || (k != STATE && is != crc)) {
    SD.remove(fresh);
    return answer(c, 400);
  }
  if (k == STATE && SD.exists(name)) {                   // the one before stays: the clock may have been at another server
    SD.remove(old);
    SD.rename(name, old);
  } else SD.remove(name);
  answer(c, SD.rename(fresh, name) ? 204 : 507);
}

static void serve(WiFiClient &c) {
  char l[128], what[8] = "", path[48] = "", sign[40] = "";
  uint32_t size = 0, crc = 0;
  bool hasSize = false;

  c.setNoDelay(true);
  if (!line(c, l, sizeof l) || sscanf(l, "%7s %47s", what, path) != 2) return;
  for (;;) {
    if (!line(c, l, sizeof l)) return;
    if (!*l) break;
    if (!strncasecmp(l, "content-length:", 15)) { size = strtoul(l + 15, nullptr, 10); hasSize = true; }
    else if (!strncasecmp(l, "x-crc32:", 8)) crc = strtoul(l + 8, nullptr, 16);
    else if (!strncasecmp(l, "x-sign:", 7)) sscanf(l + 7, " %39s", sign);
  }
  const Kind k = kindOf(path);
  lastUse = millis();
  doing = !strcmp(what, "GET") ? "sending a file" : "storing a file";
  if (k == NOTHING) answer(c, 404);
  else if (!strcmp(what, "GET")) get(c, path, k);
  else if (!strcmp(what, "PUT") && hasSize) put(c, path, k, size, crc, sign);
  else if (!strcmp(what, "DELETE") && k != STATE) {
    if (!isSigned("DELETE", path, 0, 0, sign)) answer(c, 403);
    else answer(c, SD.remove(String(ROOT) + path) ? 204 : 404);
  } else answer(c, 400);
  lastUse = millis();
}

// ---------------------------------------------------------------- the Wi-Fi
static void say(const Ask &a, padlink_state s) {
  uint8_t msg[PADLINK_SAY], ip[4];
  const IPAddress my = WiFi.localIP();
  for (int i = 0; i < 4; i++) ip[i] = my[i];
  padlink_say(msg, a.nonce, s, ip, PADLINK_PORT);
  chan->setValue(msg, sizeof msg);
  chan->notify();
  Serial.printf("files: told the clock %c\n", s);
}

static void off(const char *why) {
  if (!on) return;
  server.end();
  WiFi.disconnect(true, true);                          // and what the driver remembers
  WiFi.mode(WIFI_OFF);
  memset(joined, 0, sizeof joined);
  on = false;
  Serial.printf("files: Wi-Fi off, %s\n", why);
}

static void asked(Ask &a) {
  if (!card()) say(a, PADLINK_NO_CARD);
  else if (on && WiFi.status() == WL_CONNECTED && !strcmp(joined, a.ssid)) say(a, PADLINK_SERVES);
  else {
    const uint32_t t0 = millis();
    off("to join again");
    doing = "Wi-Fi's start";
    say(a, PADLINK_JOINS);
    WiFi.persistent(false);                             // nothing into the flash
    WiFi.mode(WIFI_STA);
    on = true;
    WiFi.begin(a.ssid, a.pass[0] ? a.pass : nullptr);
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < JOIN_MS) delay(20);
    if (WiFi.status() == WL_CONNECTED) {
      strcpy(joined, a.ssid);
      server.begin();
      server.setNoDelay(true);
      Serial.printf("files: Wi-Fi after %lu ms, %s, %d dBm, %u KB of RAM free\n", (unsigned long)(millis() - t0),
                    WiFi.localIP().toString().c_str(), WiFi.RSSI(), (unsigned)(ESP.getFreeHeap() / 1024));
      say(a, PADLINK_SERVES);
    } else {
      off("not joined");
      say(a, PADLINK_NO_WIFI);
    }
  }
  lastUse = millis();
}

static void filesTask(void *) {
  static Ask a;
  buf = (uint8_t *)malloc(BLOCK);
  if (!card()) Serial.println("files: no SD card");
  for (;;) {
    if (xQueueReceive(asks, &a, pdMS_TO_TICKS(on ? 5 : LOOK_MS)) == pdTRUE) {
      if (buf) asked(a);
      memset(&a, 0, sizeof a);
    } else if (!on && mounted) {
      if (card()) doing = "nothing, Wi-Fi off";
    }
    if (!on) continue;
    WiFiClient c = server.accept();
    if (c) {
      serve(c);
      c.clear();
      c.stop();
    } else if (millis() - lastUse > IDLE_MS) off("nobody asks any more");
  }
}

class Asks : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic *c, NimBLEConnInfo &) override {
    static Ask a;
    const NimBLEAttValue v = c->getValue();
    if (padlink_asked(v.data(), v.size(), a.nonce, a.ssid, a.pass)) xQueueOverwrite(asks, &a);
    else Serial.println("files: somebody asked without the key (flash the clock and the pad from the same Mac)");
    memset(&a, 0, sizeof a);
  }
};

void filesService(NimBLEService *svc) {
  asks = xQueueCreate(1, sizeof(Ask));
  chan = svc->createCharacteristic("5c0c1a02-7d1e-4b8a-9f3e-0d6a5c0c1a00", NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::NOTIFY, PADLINK_ASK);
  chan->setCallbacks(new Asks());
  xTaskCreatePinnedToCore(filesTask, "files", 8192, nullptr, 1, nullptr, 0);
}
