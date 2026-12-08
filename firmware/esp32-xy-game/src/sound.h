// Sound on the SID board: the clock's sound driver (firmware/common/sound)
// ticks 50 times a second from an esp_timer (its task, on core 0), so the
// music keeps its tempo when a game frame runs late. The game loop only
// starts things.
#pragma once
extern "C" {
#include "sid_driver.h"
}

void soundBegin();                 // the SID bus and the task
void soundSfx(int e);              // SD_SFX_* (= scope_sfx)
void soundMusic(bool on);          // BEAM RUNNER's theme; does nothing if already so
void soundChime(int kind, int hour);
void soundStop();                  // everything off
