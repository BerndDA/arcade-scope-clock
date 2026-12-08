// SID TUNES: .sid files from the flash (LittleFS, uploaded from data/ with
// make uploadfs) played by the shared C64 emulator (firmware/common/c64, with
// C64_PAGED: its RAM in 256-byte pages from the heap) on the SID board, with
// the clock's Sound scene (firmware/common/scope/sound.c) on the scope.
// Left/right pick the tune, fire the next song in it. The file system is
// mounted and the pages taken only while this scene is on.
#pragma once
#include "scene.h"

class TuneScene : public Scene {
public:
  void reset(bool attract) override;
  void update(float dt, Input in) override;
  void draw(DisplayList &dl) override;
  void leave() override;
};

bool tunesPlaying();
int tunesLoad();   // percent of core 0 in the emulator since the last call
