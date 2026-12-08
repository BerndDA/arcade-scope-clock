#include "tunes.h"
#include "sid_bus.h"
#include "timesync.h"
#include <Arduino.h>
#include <LittleFS.h>
#include <esp_timer.h>
extern "C" {
#include "c64.h"
#include "sid_env.h"
}

static const int MAX_TUNES = 32, MAX_PAGES = 96;   // 96 pages = 24 KB: enough for 95 % of the HVSC
static const uint32_t HEAP_KEEP = 14000;            // pages stop where the heap would fall below this
static const int MAX_VOL = 512;                     // volume writes per period kept for the digi picture

static char (*names)[40];                          // from the heap while this scene is on
static int ntunes = -1, cur = 0, curSong = 1;       // ntunes -1: not looked yet
static bool mounted = false, started = false;
static struct sid_tune tune;
static char err[40];                                // shown instead of the tune when it won't play

// ---- The player: a task woken once per period by an esp_timer ----
static TaskHandle_t task;
static esp_timer_handle_t timer;
static volatile bool quit;
static SemaphoreHandle_t done;
static uint32_t periodUs;
static int64_t t0;                                  // when this period started (us)
static uint32_t clockHz;

// What the scene draws, swapped under a spinlock once per period
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
struct Snap { uint8_t regs[25]; float env[3]; int digiN; uint8_t digi[256]; };
static Snap snap;

static struct sid_env env;                          // the envelope model, fed with every write
static uint32_t envAt;                              // its time in this period (cycles)
struct VolWrite { uint16_t cycle; uint8_t v; };
static VolWrite *vols;                              // from the heap while this scene is on
static int nvol, volStart;                          // writes to $D418 in this period; the volume before it

static int pagesTaken;
static uint8_t *pageAlloc() {
  if (pagesTaken >= MAX_PAGES || heap_caps_get_free_size(MALLOC_CAP_8BIT) < HEAP_KEEP) return nullptr;
  uint8_t *p = (uint8_t *)heap_caps_malloc(256, MALLOC_CAP_8BIT);
  if (p) pagesTaken++;
  return p;
}
static void pageFree(uint8_t *p) { heap_caps_free(p); pagesTaken--; }

// The emulator runs ahead of time: a write waits, sleeping, until its
// millisecond is due; within it, writes go out at once (up to 1 ms early).
// Spinning to the microsecond, as the nRF player does, kept core 0 busy for
// the whole frame with a real-time tune, and the picture slowed to a crawl.
// Fine for music; sample tunes (digis) will need better timing on the SID board.
static int64_t sleptUs;
extern "C" void sid_out(uint8_t reg, uint8_t val, uint32_t cycle) {
  if (cycle < 40000 && clockHz) {
    int64_t now = esp_timer_get_time(), left = t0 + (int64_t)cycle * 1000000 / clockHz - now;
    if (left >= 1000) {
      vTaskDelay(pdMS_TO_TICKS(left / 1000));
      sleptUs += esp_timer_get_time() - now;
    }
  }
  sidBusWrite(reg, val);
  if (cycle > envAt) { sid_env_run(&env, cycle - envAt); envAt = cycle; }
  sid_env_write(&env, reg, val);
  if (reg == 0x18 && vols && nvol < MAX_VOL && cycle < 65536) vols[nvol++] = { (uint16_t)cycle, (uint8_t)(val & 15) };
}

// After a period: the snapshot for the scene, and a digi's volume nibble as
// 256 samples at 22.05 kHz before the period's end (as the simulator does)
static void snapshot(uint32_t period) {
  Snap s;
  memcpy(s.regs, c64_sid_regs(), 25);
  for (int i = 0; i < 3; i++) s.env[i] = env.level[i];
  s.digiN = 0;
  if (nvol > 20) {
    uint32_t step = clockHz / 22050, from = period > 256 * step ? period - 256 * step : 0;
    int k = 0, v = volStart;
    bool moves = false;
    for (int i = 0; i < 256; i++) {
      uint32_t c = from + i * step;
      while (k < nvol && vols[k].cycle <= c) v = vols[k++].v;
      s.digi[i] = (uint8_t)v;
      if (i && s.digi[i] != s.digi[0]) moves = true;
    }
    if (moves) s.digiN = 256;
  }
  volStart = nvol ? vols[nvol - 1].v : volStart;
  portENTER_CRITICAL(&mux);
  snap = s;
  portEXIT_CRITICAL(&mux);
}

static void onTimer(void *) { xTaskNotifyGive(task); }

static int64_t busyUs;   // in the emulator, not sleeping: the load
static void playerTask(void *) {
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    if (quit) break;
    t0 = esp_timer_get_time();
    nvol = 0; envAt = 0;
    sleptUs = 0;
    c64_play();
    uint32_t period = c64_period_cycles();
    sid_env_run(&env, period > envAt ? period - envAt : 0);
    snapshot(period);
    busyUs += esp_timer_get_time() - t0 - sleptUs;
    uint32_t us = (uint32_t)((uint64_t)period * 1000000 / clockHz);
    if (us != periodUs) { periodUs = us; esp_timer_stop(timer); esp_timer_start_periodic(timer, us); }   // a tune may change its speed
  }
  xSemaphoreGive(done);
  vTaskDelete(nullptr);
}

static void stop() {
  if (!task) return;
  esp_timer_stop(timer);
  quit = true;
  xTaskNotifyGive(task);
  xSemaphoreTake(done, portMAX_DELAY);
  task = nullptr;
  c64_reset();                     // back to the heap (but for two pages of vectors)
  sidBusReset();
  sidBusWrite(0x18, 0x0F);         // volume 15 again, for the game sounds
}

// Load tune i and start song (0: its start song); false with err set
static bool start(int i, int song) {
  stop();
  err[0] = 0;
  File f = LittleFS.open(String("/") + names[i], "r");
  uint8_t hdr[C64_HEADER_MAX];
  int n = f ? f.read(hdr, sizeof hdr) : 0;
  int e = n > 0 ? sid_parse(hdr, n, f.size(), &tune) : -1;
  if (e) { snprintf(err, sizeof err, "%s", n > 0 ? sid_strerror(e) : "CAN'T READ"); f.close(); return false; }
  c64_set_pager(pageAlloc, pageFree);
  c64_reset();
  f.seek(tune.data_offset);
  uint8_t buf[256];
  for (uint32_t off = 0; off < tune.data_len;) {
    int r = f.read(buf, tune.data_len - off < sizeof buf ? tune.data_len - off : sizeof buf);
    if (r <= 0) break;
    c64_load((uint16_t)(tune.load + off), buf, r);
    off += r;
  }
  f.close();
  curSong = song ? song : tune.start_song;
  sid_env_reset(&env);
  memset(&snap, 0, sizeof snap);
  nvol = 0; volStart = 0; envAt = 0;
  // The tune's clock, known before init (c64_clock_hz() only after c64_start): its writes wait by it
  clockHz = ((tune.flags >> 2) & 3) == 2 ? 1022727 : 985248;
  sidBusReset();
  t0 = esp_timer_get_time();
  if (c64_start(&tune, curSong) < 0) Serial.println("tune: init didn't return; playing what it set up");
  if (c64_pages_short()) snprintf(err, sizeof err, "TOO BIG: %d KB OF RAM", MAX_PAGES / 4);
  periodUs = (uint32_t)((uint64_t)c64_period_cycles() * 1000000 / clockHz);
  Serial.printf("tune %d/%d: %s by %s, song %d/%d, %s, %.2f Hz, %d pages (%d KB)%s\n", i + 1, ntunes, tune.name,
                tune.author, curSong, tune.songs, c64_mode_name(), 1e6f / periodUs, c64_pages_used(),
                c64_pages_used() / 4, c64_pages_short() ? ": too few, it may sound wrong" : "");
  quit = false;
  if (!done) done = xSemaphoreCreateBinary();
  if (!timer) { esp_timer_create_args_t a = {}; a.callback = onTimer; a.name = "tune"; esp_timer_create(&a, &timer); }
  // Above the game task: the writes keep their time when a frame is slow
  xTaskCreatePinnedToCore(playerTask, "tune", 3072, nullptr, 3, &task, 0);
  esp_timer_start_periodic(timer, periodUs);
  return true;
}

static void scan() {
  ntunes = 0;
  if (!names) names = (char (*)[40])malloc(MAX_TUNES * sizeof names[0]);
  if (!vols) vols = (VolWrite *)malloc(MAX_VOL * sizeof vols[0]);
  if (!names || !vols) { Serial.println("tunes: out of memory"); return; }
  File dir = LittleFS.open("/");
  for (File f = dir.openNextFile(); f && ntunes < MAX_TUNES; f = dir.openNextFile()) {
    const char *nm = f.name();
    size_t l = strlen(nm);
    if (l > 4 && l < sizeof names[0] && !strcasecmp(nm + l - 4, ".sid")) strcpy(names[ntunes++], nm);
  }
  qsort(names, ntunes, sizeof names[0], [](const void *a, const void *b) { return strcasecmp((const char *)a, (const char *)b); });
  Serial.printf("tunes: %d .sid file(s) in the flash\n", ntunes);
}

bool tunesPlaying() { return task != nullptr; }

int tunesLoad() {
  static int64_t last;
  int64_t now = esp_timer_get_time(), b = busyUs;
  busyUs = 0;
  int pct = last && now > last ? (int)(b * 100 / (now - last)) : 0;
  last = now;
  return pct;
}

void TuneScene::reset(bool) { started = false; }

void TuneScene::update(float, Input in) {
  static Input prev;
  // Not while the Wi-Fi time sync runs: the heap is short then
  if (!started && !timeSyncBusy()) {
    started = true;
    if (!mounted) mounted = LittleFS.begin(false);   // no formatting: an empty partition just has no tunes
    if (mounted) scan(); else { ntunes = 0; Serial.println("tunes: no file system in the flash (make uploadfs)"); }
    if (ntunes) start(cur % ntunes, 0);
  }
  if (started && ntunes) {
    if (in.left && !prev.left) { cur = (cur + ntunes - 1) % ntunes; start(cur, 0); }
    if (in.right && !prev.right) { cur = (cur + 1) % ntunes; start(cur, 0); }
    if (in.fire && !prev.fire) start(cur, curSong % tune.songs + 1);
  }
  prev = in;
}

void TuneScene::draw(DisplayList &dl) {
  static struct scope_sound snd;
  memset(&snd, 0, sizeof snd);
  if (!started || !ntunes || !task) {
    snd.on = false;
    snprintf(snd.hint, sizeof snd.hint, "%s", !started ? "WAITING FOR WI-FI" : !ntunes ? "NO TUNES: MAKE UPLOADFS" : err);
  } else {
    snd.on = true;
    snd.mode = SCOPE_SND_TUNE;
    snd.chip8580 = ((tune.flags >> 4) & 3) == 2;
    portENTER_CRITICAL(&mux);
    memcpy(snd.regs, snap.regs, 25);
    for (int i = 0; i < 3; i++) snd.env[i] = snap.env[i];
    snd.digi_n = snap.digiN;
    memcpy(snd.digi, snap.digi, sizeof snd.digi);
    portEXIT_CRITICAL(&mux);
    snd.digi_rate = 22050;
    snprintf(snd.name, sizeof snd.name, "%s", tune.name);
    if (*err) snprintf(snd.author, sizeof snd.author, "%s", err);
    else if (tune.songs > 1) snprintf(snd.author, sizeof snd.author, "%s  %d/%d", tune.author, curSong, tune.songs);
    else snprintf(snd.author, sizeof snd.author, "%s", tune.author);
  }
  struct scope_dl *s = scopeList();
  scope_dl_begin(s, 0, 0);
  scope_scene_sound(s, &snd, 1.0f / 50);
  drawOrbits(dl, *s);
}

void TuneScene::leave() {
  stop();
  if (mounted) { LittleFS.end(); mounted = false; }
  free(names); names = nullptr;
  free(vols); vols = nullptr;
  ntunes = -1;
  started = false;
}
