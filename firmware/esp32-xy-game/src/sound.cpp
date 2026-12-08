#include "sound.h"
#include "sid_bus.h"
#include <Arduino.h>
#include <esp_timer.h>

static SemaphoreHandle_t lock;   // the driver is called from the game task and ticked here

// In the esp_timer task: no stack of its own (RAM is tight), and it runs
// above the game task. A tick is a few dozen writes at most, well under 1 ms.
static void tick(void *) {
  xSemaphoreTake(lock, portMAX_DELAY);
  sd_tick();
  xSemaphoreGive(lock);
}

void soundBegin() {
  lock = xSemaphoreCreateMutex();
  sidBusBegin();
  sd_init(sidBusWrite);
  sidBusWrite(0x18, 0x0F);   // volume 15, filter off
  esp_timer_create_args_t args = {};
  args.callback = tick;
  args.name = "sound";
  esp_timer_handle_t timer;
  esp_timer_create(&args, &timer);
  esp_timer_start_periodic(timer, 20000);
}

#define LOCKED(x) do { xSemaphoreTake(lock, portMAX_DELAY); x; xSemaphoreGive(lock); } while (0)

void soundSfx(int e) { if (lock) LOCKED(sd_sfx(e)); }
void soundMusic(bool on) {
  if (!lock) return;
  LOCKED(if (on && !sd_music_on()) sd_music(); else if (!on) sd_stop_music());
}
void soundChime(int kind, int hour) { if (lock) LOCKED(sd_chime(kind, hour)); }
void soundStop() {
  if (!lock) return;
  LOCKED(sd_clear(); sidBusReset(); sidBusWrite(0x18, 0x0F));
}
