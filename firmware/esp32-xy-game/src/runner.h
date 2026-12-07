// BEAM RUNNER, a copy of firmware/common/scope/runner.c: a jump and run through
// levels drawn as ASCII maps. Left/right run, fire jumps (hold for higher).
#pragma once
#include "game.h"
#include <math.h>

class Runner : public Scene {
public:
  void reset(bool attract) override;
  void update(float dt, Input in) override;
  void draw(DisplayList &dl) override;

private:
  enum State { ATTRACT, PLAY, DEAD, OVER, CLEAR };
  struct Ring { float x, y, ph; bool got; };
  struct Enemy { float x, y, vx, rot; bool alive; };
  struct Spring { float x, y, t; };
  struct Check { float x, y; bool on; };
  struct Cell { int c, r; };
  struct Edge { float x0, y0, x1, y1; };
  struct Fx { float x, y, r, t, life, a; int n; };
  struct Player { float x, y, vx, vy, face, squash, coyote, buf, walk; bool onGround, jumping; };
  static const int MAX_RINGS = 64, MAX_ENEMIES = 16, MAX_SPRINGS = 8, MAX_CHECKS = 8, MAX_SPIKES = 24, MAX_EDGES = 160, MAX_FX = 8;

  State state, prevState;
  bool attract, jumpPrev, firePrev;
  int score, lives, rings, li, W, R;
  float t, levelT, clearT, deadT, overT, aiHold, cam;
  const char *const *map;
  Ring ringList[MAX_RINGS]; int nrings;
  Enemy enemies[MAX_ENEMIES]; int nenemies;
  Spring springs[MAX_SPRINGS]; int nsprings;
  Check checks[MAX_CHECKS]; int nchecks;
  Cell spikes[MAX_SPIKES]; int nspikes;
  Edge edges[MAX_EDGES]; int nedges;
  Fx fx[MAX_FX]; int nfx;
  float startX, startY, goalX, goalY, spawnX, spawnY;
  bool hasGoal;
  Player p;

  void load(int i);
  void buildEdges();
  void respawn();
  void die();
  Input ai(float dt);
  float rowY(int r) const;
  int rowOf(float y) const;
  char tile(int c, int r) const;
  bool solid(int c, int r) const;
  bool solidAt(float x, float y) const { return solid((int)floorf(x / TILE), rowOf(y)); }
  float clampCam(float x) const;
  template <class F> bool boxHits(float x, float y, F test) const;
  void boom(float x, float y, float r, int n, float a);
  static constexpr float TILE = .12f;
};
