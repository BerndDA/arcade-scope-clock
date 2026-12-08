// The games and clock faces as the main loop sees them. The games themselves
// are firmware/common/scope (CORE GUARD, BEAM RUNNER, RING DIVER), the same C
// code as on the clock and in the simulator.
#pragma once
#include "orbits.h"

struct Input { bool left, right, fire; };

// Where the games' sound effects go (SCOPE_SFX_*); null: dropped
extern void (*sceneSfx)(int e);

// What every game offers the main loop
class Scene {
public:
  virtual void reset(bool attract) = 0;   // attract: plays itself until fire
  virtual void update(float dt, Input in) = 0;
  virtual void draw(DisplayList &dl) = 0;
  virtual void leave() {}                 // another scene takes over
  virtual ~Scene() {}
};

// One of the common games, by its three calls
class ScopeGame : public Scene {
public:
  ScopeGame(void (*r)(bool), void (*u)(float, struct scope_input), void (*d)(struct scope_dl *))
    : resetFn(r), updateFn(u), drawFn(d) {}
  void reset(bool attract) override { resetFn(attract); }
  void update(float dt, Input in) override {
    updateFn(dt, scope_input{ in.left, in.right, in.fire });
    for (int e; (e = scope_sfx_take()) >= 0;) if (sceneSfx) sceneSfx(e);
  }
  void draw(DisplayList &dl) override {
    struct scope_dl *s = scopeList();
    scope_dl_begin(s, 0, 0);
    drawFn(s);
    drawOrbits(dl, *s);
  }

private:
  void (*resetFn)(bool);
  void (*updateFn)(float, struct scope_input);
  void (*drawFn)(struct scope_dl *);
};
