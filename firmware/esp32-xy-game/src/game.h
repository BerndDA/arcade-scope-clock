// CORE GUARD, ported from simulator/js/core-guard.js: a turret circles the
// core and shoots the rocks that fall in. Eight shield segments protect the core.
#pragma once
#include "draw.h"

struct Input { bool left, right, fire; };

class Game {
public:
  void reset(bool attract);
  void update(float dt, Input in);
  void draw(DisplayList &dl);
  bool playing() const { return state == PLAY; }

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
