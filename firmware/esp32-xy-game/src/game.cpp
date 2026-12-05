#include "game.h"
#include <esp_random.h>
#include <math.h>
#include <stdio.h>

static const float TAU = 6.2831853f, PI_F = 3.1415927f, HALF_PI = PI_F / 2, OCT = TAU / 8;
static const float TURRET_R = .34f, SHIELD_R = .17f;

static float rnd(float a, float b) { return a + (esp_random() >> 8) * (1.0f / 16777216.0f) * (b - a); }
static float wrapA(float a) { while (a > PI_F) a -= TAU; while (a < -PI_F) a += TAU; return a; }
static int octantOf(float x, float y) { float p = atan2f(y, -x); if (p < 0) p += TAU; return (int)floorf(p / OCT) & 7; }

void Game::reset(bool att) {
  attract = att; state = att ? ATTRACT : PLAY;
  score = 0; shield = 0xFF; turret = -HALF_PI;
  nshots = nrocks = nfx = 0;
  spawnT = .8f; wave = 1; kills = 0; cool = 0; overT = 0; t = 0;
  alive = coreAlive = true; firePrev = false;
}

Input Game::ai() {
  Input r = {};
  const Rock *best = nullptr; float bd = 1e9f;
  for (int i = 0; i < nrocks; i++) { float d = hypotf(rocks[i].x, rocks[i].y); if (d < bd && d < 1.25f) { bd = d; best = &rocks[i]; } }
  if (!best) return r;
  float diff = wrapA(atan2f(best->y, best->x) - turret);
  r.left = diff > .05f; r.right = diff < -.05f; r.fire = fabsf(diff) < .12f;
  return r;
}

void Game::boom(float x, float y, float r, int n) {
  if (nfx < MAX_FX) fx[nfx++] = { x, y, r, 0, .55f, rnd(0, TAU), n };
}

void Game::gameOver() { if (state != OVER) { state = OVER; overT = 0; } }

void Game::update(float dt, Input input) {
  t += dt;
  bool fireEdge = input.fire && !firePrev; firePrev = input.fire;
  if (state == ATTRACT && fireEdge) { reset(false); return; }
  if (state == OVER) {
    overT += dt;
    if (overT > 1.5f && fireEdge) { reset(false); return; }
    if (overT > (attract ? 3 : 10)) { reset(true); return; }
  }
  Input inp = state == ATTRACT ? ai() : state == PLAY ? input : Input{};
  if (inp.left) turret += 3.2f * dt;
  if (inp.right) turret -= 3.2f * dt;
  cool -= dt;
  if (inp.fire && alive && cool <= 0 && nshots < MAX_SHOTS) {
    float c = cosf(turret), s = sinf(turret);
    shots[nshots++] = { c * (TURRET_R + .07f), s * (TURRET_R + .07f), c * 1.6f, s * 1.6f, false };
    cool = .17f;
  }
  for (int i = 0; i < nshots; i++) { shots[i].x += shots[i].vx * dt; shots[i].y += shots[i].vy * dt; }

  spawnT -= dt;
  if (spawnT <= 0) {
    float a = rnd(0, TAU), sp = .1f + .015f * wave + rnd(0, .05f), dev = rnd(-.35f, .35f);
    if (nrocks < MAX_ROCKS)
      rocks[nrocks++] = { cosf(a) * 1.45f, sinf(a) * 1.45f, -cosf(a + dev) * sp, -sinf(a + dev) * sp, .08f, rnd(0, TAU), rnd(-3, 3), false };
    spawnT = fmaxf(.6f, 2.6f - wave * .15f) * rnd(.7f, 1.3f);
  }
  for (int i = 0; i < nrocks; i++) {
    Rock &r = rocks[i];
    float d = hypotf(r.x, r.y); if (d == 0) d = 1;
    r.vx -= r.x / d * .02f * dt; r.vy -= r.y / d * .02f * dt;   // the core pulls
    r.x += r.vx * dt; r.y += r.vy * dt; r.rot += r.spin * dt;
  }

  // Shots against rocks
  Rock born[MAX_ROCKS]; int nborn = 0;
  for (int i = 0; i < nrocks; i++) {
    Rock &r = rocks[i];
    for (int j = 0; j < nshots; j++) {
      Shot &s = shots[j];
      if (s.dead || r.dead || hypotf(s.x - r.x, s.y - r.y) >= r.r + .02f) continue;
      s.dead = r.dead = true;
      score += r.r > .06f ? 20 : 50;
      boom(r.x, r.y, r.r);
      if (r.r > .06f) {
        float d = hypotf(r.vx, r.vy); if (d == 0) d = 1;
        float px = -r.vy / d * .12f, py = r.vx / d * .12f;
        for (int sg = 1; sg >= -1; sg -= 2)
          if (nborn < MAX_ROCKS) born[nborn++] = { r.x, r.y, r.vx + px * sg, r.vy + py * sg, .045f, r.rot, rnd(-5, 5), false };
      } else if (++kills % 12 == 0) {
        wave++;
        for (int k = 0; k < 8; k++) if (!(shield >> k & 1)) { shield |= 1 << k; break; }
      }
    }
  }
  // Rocks against shield, core and turret
  for (int i = 0; i < nrocks; i++) {
    Rock &r = rocks[i];
    if (r.dead) continue;
    float d = hypotf(r.x, r.y);
    float tx = cosf(turret) * TURRET_R, ty = sinf(turret) * TURRET_R;
    if (coreAlive && d < SHIELD_R + r.r) {
      r.dead = true;
      int k = octantOf(r.x, r.y);
      if (shield >> k & 1) { shield &= ~(1 << k); boom(r.x, r.y, r.r); }
      else { boom(0, 0, .2f, 8); coreAlive = alive = false; gameOver(); }
    } else if (alive && hypotf(r.x - tx, r.y - ty) < r.r + .04f) {
      r.dead = true; alive = false;
      boom(r.x, r.y, r.r); boom(tx, ty, .12f, 6);
      gameOver();
    }
  }
  int n = 0;
  for (int i = 0; i < nshots; i++) if (!shots[i].dead && hypotf(shots[i].x, shots[i].y) < 1.5f) shots[n++] = shots[i];
  nshots = n;
  n = 0;
  for (int i = 0; i < nrocks; i++) if (!rocks[i].dead && hypotf(rocks[i].x, rocks[i].y) < 2) rocks[n++] = rocks[i];
  for (int i = 0; i < nborn && n < MAX_ROCKS; i++) rocks[n++] = born[i];
  nrocks = n;
  n = 0;
  for (int i = 0; i < nfx; i++) { fx[i].t += dt; if (fx[i].t < fx[i].life) fx[n++] = fx[i]; }
  nfx = n;
}

void Game::draw(DisplayList &dl) {
  if (coreAlive) {
    dl.circle(0, 0, .055f + .01f * sinf(t * 6));
    if (shield) dl.circle(0, 0, SHIELD_R, shield);
  }
  if (alive) {
    float c = cosf(turret), s = sinf(turret);
    float tx = c * (TURRET_R + .07f), ty = s * (TURRET_R + .07f);
    float bx = c * (TURRET_R - .02f), by = s * (TURRET_R - .02f);
    float b1x = bx - s * .045f, b1y = by + c * .045f, b2x = bx + s * .045f, b2y = by - c * .045f;
    dl.line(b1x, b1y, tx, ty); dl.line(tx, ty, b2x, b2y); dl.line(b2x, b2y, b1x, b1y);
  }
  for (int i = 0; i < nshots; i++) {
    const Shot &s = shots[i];
    float d = hypotf(s.vx, s.vy);
    dl.line(s.x, s.y, s.x - s.vx / d * .05f, s.y - s.vy / d * .05f);
  }
  for (int i = 0; i < nrocks; i++) {
    const Rock &r = rocks[i];
    if (hypotf(r.x, r.y) > 1.3f) continue;
    dl.circle(r.x, r.y, r.r);
    float dx = cosf(r.rot) * r.r * .75f, dy = sinf(r.rot) * r.r * .75f;
    dl.line(r.x - dx, r.y - dy, r.x + dx, r.y + dy);
  }
  for (int i = 0; i < nfx; i++) {
    const Fx &f = fx[i];
    float k = f.t / f.life;
    uint8_t mask = 0;
    for (int j = 0; j < 8; j++) if (rnd(0, 1) > k) mask |= 1 << j;   // the ring breaks up
    dl.circle(f.x, f.y, f.r * (.3f + 1.6f * k), mask);
    for (int j = 0; j < f.n; j++) {
      float a = f.a + (float)j / f.n * TAU, r0 = f.r * (.5f + 2.2f * k), r1 = r0 + .03f;
      dl.line(f.x + cosf(a) * r0, f.y + sinf(a) * r0, f.x + cosf(a) * r1, f.y + sinf(a) * r1);
    }
  }
  char buf[8];
  snprintf(buf, sizeof buf, "%05d", score % 100000);
  dl.text(buf, 0, .9f, .1f);
  if (state == ATTRACT) {
    dl.text("CORE GUARD", 0, .66f, .12f);
    if ((int)floorf(t * 1.5f) % 2 == 0) dl.text("PRESS FIRE", 0, -.68f, .09f);
  } else if (state == OVER) {
    dl.text("GAME OVER", 0, -.62f, .13f);
  }
}
