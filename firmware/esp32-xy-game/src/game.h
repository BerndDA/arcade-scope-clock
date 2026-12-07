// CORE GUARD, a copy of firmware/common/scope/core_guard.c: a turret circles the
// core and shoots the rocks that fall in. Eight shield segments protect the core.
#pragma once
#include "draw.h"

struct Input { bool left, right, fire; };

// What every game offers the main loop
class Scene {
public:
  virtual void reset(bool attract) = 0;   // attract: plays itself until fire
  virtual void update(float dt, Input in) = 0;
  virtual void draw(DisplayList &dl) = 0;
  virtual ~Scene() {}
};

class Game : public Scene {
public:
  void reset(bool attract) override;
  void update(float dt, Input in) override;
  void draw(DisplayList &dl) override;

private:
  enum State { ATTRACT, PLAY, OVER };
  struct Shot { float x, y, vx, vy; bool dead; };
  struct Rock { float x, y, vx, vy, r, rot, spin; bool dead; };
  struct Fx { float x, y, r, t, life, a; int n; };
  static const int MAX_SHOTS = 5, MAX_ROCKS = 48, MAX_FX = 24;

  State state;
  bool attract, alive, coreAlive, firePrev;
  int score, wave, kills, nshots, nrocks, nfx;
  uint8_t shield;
  float turret, spawnT, cool, overT, t;
  Shot shots[MAX_SHOTS];
  Rock rocks[MAX_ROCKS];
  Fx fx[MAX_FX];

  Input ai();
  void boom(float x, float y, float r, int n = 4);
  void gameOver();
};
