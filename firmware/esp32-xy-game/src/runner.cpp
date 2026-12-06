#include "runner.h"
#include "levels.h"
#include <esp_random.h>
#include <stdio.h>
#include <string.h>

static const float TAU = 6.2831853f, HALF_PI = TAU / 4;
static const float RUN_V = 1.0f, GRAV = 4.5f, JUMP_V = 1.95f, SPRING_V = 2.9f, PW = .07f, PH = .1f, LEVEL_Y0 = -.92f;

static float rnd01() { return (esp_random() >> 8) * (1.0f / 16777216.0f); }
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float signf(float v) { return v > 0 ? 1.f : v < 0 ? -1.f : 0.f; }
static int rowLen[16];

float Runner::rowY(int r) const { return (R - 1 - r) * TILE; }
int Runner::rowOf(float y) const { return R - 1 - (int)floorf(y / TILE); }
char Runner::tile(int c, int r) const {
  if (c < 0 || r < 0 || r >= R || c >= rowLen[r]) return ' ';
  return map[r][c];
}
bool Runner::solid(int c, int r) const { return c < 0 || c >= W || tile(c, r) == '='; }
float Runner::clampCam(float x) const { float w = W * TILE; return w <= 2 ? w / 2 : clampf(x, 1, w - 1); }

template <class F> bool Runner::boxHits(float x, float y, F test) const {
  int c0 = (int)floorf((x - PW / 2) / TILE), c1 = (int)floorf((x + PW / 2 - 1e-6f) / TILE);
  int r0 = rowOf(y + PH - 1e-6f), r1 = rowOf(y);
  for (int r = r0; r <= r1; r++) for (int c = c0; c <= c1; c++) if (test(c, r)) return true;
  return false;
}

void Runner::reset(bool att) {
  attract = att; state = att ? ATTRACT : PLAY;
  score = 0; lives = 3; rings = 0; t = 0; jumpPrev = false; firePrev = true; aiHold = 0;
  load(0);
}

void Runner::load(int i) {
  li = i % NUM_LEVELS;
  map = LEVELS[li].map; R = LEVELS[li].rows; W = 0;
  for (int r = 0; r < R; r++) { rowLen[r] = strlen(map[r]); if (rowLen[r] > W) W = rowLen[r]; }
  nrings = nenemies = nsprings = nchecks = nspikes = nfx = 0;
  levelT = clearT = 0; hasGoal = false; startX = startY = 0;
  for (int r = 0; r < R; r++) for (int c = 0; c < rowLen[r]; c++) {
    char ch = map[r][c];
    float x = (c + .5f) * TILE, y = rowY(r);
    if (ch == 'o' && nrings < MAX_RINGS) ringList[nrings++] = { x, y + TILE / 2, c * .7f, false };
    else if (ch == 'E' && nenemies < MAX_ENEMIES) enemies[nenemies++] = { x, y, -.3f, 0, true };
    else if (ch == 'S' && nsprings < MAX_SPRINGS) springs[nsprings++] = { x, y, 0 };
    else if (ch == 'C' && nchecks < MAX_CHECKS) checks[nchecks++] = { x, y, false };
    else if (ch == '^' && nspikes < MAX_SPIKES) spikes[nspikes++] = { c, r };
    else if (ch == 'P') { startX = x; startY = y; }
    else if (ch == 'F') { goalX = x; goalY = y + .1f; hasGoal = true; }
  }
  spawnX = startX; spawnY = startY;
  buildEdges();
  respawn();
}

// Only the outline of solid ground: every exposed tile edge, merged into long lines
void Runner::buildEdges() {
  nedges = 0;
  auto s = [&](int c, int r) { return c >= 0 && c < W && tile(c, r) == '='; };
  auto add = [&](float x0, float y0, float x1, float y1) { if (nedges < MAX_EDGES) edges[nedges++] = { x0, y0, x1, y1 }; };
  for (int r = 0; r < R; r++) for (int k = 0; k < 2; k++) {
    int dr = k ? 1 : -1; float yOff = k ? 0 : TILE;
    if (dr == 1 && r == R - 1) continue;
    int run = -1;
    for (int c = 0; c <= W; c++) {
      bool e = c < W && s(c, r) && !s(c, r + dr);
      if (e && run < 0) run = c;
      if (!e && run >= 0) { float y = rowY(r) + yOff; add(run * TILE, y, c * TILE, y); run = -1; }
    }
  }
  for (int c = 0; c < W; c++) for (int k = 0; k < 2; k++) {
    int dc = k ? 1 : -1; float xOff = k ? TILE : 0;
    int run = -1;
    for (int r = 0; r <= R; r++) {
      bool e = r < R && s(c, r) && !s(c + dc, r);
      if (e && run < 0) run = r;
      if (!e && run >= 0) { float x = c * TILE + xOff; add(x, rowY(r - 1), x, rowY(run) + TILE); run = -1; }
    }
  }
}

void Runner::respawn() {
  p = {};
  p.x = spawnX; p.y = spawnY + .001f; p.face = 1;
  cam = clampCam(p.x);
}

void Runner::boom(float x, float y, float r, int n, float a) {
  if (nfx < MAX_FX) fx[nfx++] = { x, y, r, 0, n == 6 ? .8f : .45f, a, n };
}

Input Runner::ai(float dt) {
  float ahead = p.x + .16f;
  auto floorAt = [&](float x) { for (int k = 0; k < 4; k++) if (solidAt(x, p.y - .05f - k * TILE)) return true; return false; };
  bool want = !floorAt(ahead) && !floorAt(ahead + TILE);   // a gap
  want = want || solidAt(p.x + .1f, p.y + .05f);          // a wall
  for (int i = 0; i < nspikes && !want; i++) {
    float sx = (spikes[i].c + .5f) * TILE - p.x;
    want = sx > 0 && sx < .25f && fabsf(rowY(spikes[i].r) - p.y) < .1f;
  }
  for (int i = 0; i < nenemies && !want; i++) {
    const Enemy &e = enemies[i];
    want = e.alive && e.x - p.x > 0 && e.x - p.x < .32f && fabsf(e.y - p.y) < .12f;
  }
  if (want && p.onGround && aiHold <= 0) aiHold = .4f;
  aiHold -= dt;
  Input r = {}; r.right = true; r.fire = aiHold > .05f;
  return r;
}

void Runner::die() {
  if (state == DEAD) return;
  prevState = state; state = DEAD; deadT = 0;
  // A fall ends below the screen; the simulator clamps shape centres onto it, the
  // DAC path clips them away, so pin the burst to the bottom edge as the simulator shows it.
  boom(p.x, fmaxf(p.y + .05f, -1 - LEVEL_Y0), .06f, 6, 0);
}

void Runner::update(float dt, Input input) {
  t += dt; levelT += dt;
  Input inp = state == ATTRACT ? ai(dt) : input;
  bool jump = inp.fire, edge = jump && !jumpPrev; jumpPrev = jump;
  if (state == ATTRACT && input.fire && !firePrev) { reset(false); firePrev = true; return; }
  firePrev = input.fire;
  int n = 0;
  for (int i = 0; i < nfx; i++) { fx[i].t += dt; if (fx[i].t < fx[i].life) fx[n++] = fx[i]; }
  nfx = n;
  for (int i = 0; i < nsprings; i++) springs[i].t = fmaxf(0, springs[i].t - dt);
  for (int i = 0; i < nenemies; i++) {
    Enemy &e = enemies[i];
    if (!e.alive) continue;
    e.rot += dt * 4;
    float nx = e.x + e.vx * dt, front = nx + signf(e.vx) * .05f;
    if (solidAt(front, e.y + .04f) || !solidAt(front, e.y - .02f)) e.vx = -e.vx; else e.x = nx;
  }
  if (state == OVER) {
    overT += dt;
    if (overT > 1.5f && edge) reset(false);
    else if (overT > 8) reset(true);
    return;
  }
  if (state == DEAD) {
    if ((deadT += dt) > 1.3f) {
      if (prevState == ATTRACT) { state = ATTRACT; respawn(); }
      else if (--lives <= 0) { state = OVER; overT = 0; }
      else { state = PLAY; respawn(); }
    }
    return;
  }
  if (state == CLEAR) {
    if ((clearT += dt) > 2.5f) { State st = attract ? ATTRACT : PLAY; load(li + 1); state = st; }
    return;
  }
  // Run and jump: acceleration, coyote time, jump buffer, short hops when jump is released
  float ax = inp.left && !inp.right ? -1 : inp.right && !inp.left ? 1 : 0;
  if (ax) p.face = ax;
  p.vx += (ax * RUN_V - p.vx) * fminf(1, dt * (p.onGround ? 12 : 5));
  p.coyote = p.onGround ? .09f : p.coyote - dt;
  p.buf = edge ? .12f : p.buf - dt;
  if (p.buf > 0 && p.coyote > 0) { p.vy = JUMP_V; p.buf = 0; p.coyote = 0; p.onGround = false; p.jumping = true; }
  if (p.vy <= 0) p.jumping = false;
  p.vy -= GRAV * dt * (p.vy > 0 && p.jumping && !jump ? 2.5f : 1);   // release jump early for a short hop
  p.vy = fmaxf(p.vy, -3.5f);
  auto solidT = [&](int c, int r) { return solid(c, r); };
  const int steps = 2;
  p.onGround = false;
  for (int k = 0; k < steps; k++) {
    p.x += p.vx * dt / steps;
    if (boxHits(p.x, p.y, solidT)) {
      p.x = p.vx > 0 ? floorf((p.x + PW / 2) / TILE) * TILE - PW / 2 - 1e-4f : (floorf((p.x - PW / 2) / TILE) + 1) * TILE + PW / 2 + 1e-4f;
      p.vx = 0;
    }
    float vy0 = p.vy;
    p.y += p.vy * dt / steps;
    if (boxHits(p.x, p.y, solidT)) {
      if (p.vy < 0) { p.y = (floorf(p.y / TILE) + 1) * TILE; p.onGround = true; if (vy0 < -1.2f) p.squash = .12f; }
      else p.y = floorf((p.y + PH) / TILE) * TILE - PH - 1e-4f;
      p.vy = 0;
    }
  }
  if (!p.onGround && p.vy <= 0 && boxHits(p.x, p.y - .003f, solidT)) p.onGround = true;
  p.squash = fmaxf(0, p.squash - dt);
  if (p.onGround && fabsf(p.vx) > .1f) p.walk += dt * fabsf(p.vx) * 22;
  // Things to touch
  if (boxHits(p.x, p.y, [&](int c, int r) { return tile(c, r) == '^' && p.y < rowY(r) + TILE * .5f; })) { die(); return; }
  for (int i = 0; i < nsprings; i++) {
    Spring &s = springs[i];
    if (fabsf(p.x - s.x) < TILE * .5f + PW / 2 && p.y < s.y + TILE * .6f && p.y + PH > s.y && p.vy <= 0) {
      p.vy = SPRING_V; p.onGround = false; p.jumping = false; s.t = .25f;
    }
  }
  for (int i = 0; i < nrings; i++) {
    Ring &g = ringList[i];
    if (!g.got && fabsf(p.x - g.x) < .07f && fabsf(p.y + .05f - g.y) < .08f) { g.got = true; rings++; score += 10; }
  }
  for (int i = 0; i < nchecks; i++) {
    Check &c = checks[i];
    if (!c.on && fabsf(p.x - c.x) < .08f && fabsf(p.y - c.y) < .15f) { c.on = true; spawnX = c.x; spawnY = c.y; }
  }
  for (int i = 0; i < nenemies; i++) {
    Enemy &e = enemies[i];
    if (!e.alive || fabsf(p.x - e.x) > .07f || p.y > e.y + .09f || p.y + PH < e.y) continue;
    if (p.vy < 0 && p.y > e.y + .035f) {
      e.alive = false; p.vy = 1.3f; p.jumping = false; score += 100;
      boom(e.x, e.y + .045f, .04f, 4, e.rot);
    } else { die(); return; }
  }
  if (p.y < -.25f) { die(); return; }
  if (hasGoal && fabsf(p.x - goalX) < .09f && fabsf(p.y + .05f - goalY) < .14f) {
    state = CLEAR; clearT = 0; score += 500 + 50 * (int)fmaxf(0, 60 - floorf(levelT));
  }
  cam += (clampCam(p.x + p.face * .25f) - cam) * fminf(1, dt * 3);
}

void Runner::draw(DisplayList &dl) {
  float X0 = cam - 1.15f, X1 = cam + 1.15f;
  auto sx = [&](float x) { return x - cam; };
  auto sy = [&](float y) { return y + LEVEL_Y0; };
  auto vis = [&](float x) { return x > X0 && x < X1; };
  for (int i = 0; i < nedges; i++) {
    const Edge &e = edges[i];
    if (e.y0 == e.y1) { float a = fmaxf(e.x0, X0), b = fminf(e.x1, X1); if (b - a > .005f) dl.line(sx(a), sy(e.y0), sx(b), sy(e.y1)); }
    else if (vis(e.x0)) dl.line(sx(e.x0), sy(fmaxf(e.y0, -.1f)), sx(e.x1), sy(e.y1));
  }
  for (int i = 0; i < nspikes; i++) {
    float x = spikes[i].c * TILE; if (!vis(x)) continue;
    float y = sy(rowY(spikes[i].r));
    for (int k = 0; k < 2; k++) {
      float a = sx(x + k * TILE / 2);
      dl.line(a, y, a + TILE / 4, y + TILE * .45f); dl.line(a + TILE / 4, y + TILE * .45f, a + TILE / 2, y);
    }
  }
  for (int i = 0; i < nsprings; i++) {
    const Spring &s = springs[i];
    if (!vis(s.x)) continue;
    float h = TILE * (s.t > 0 ? .3f : .55f), x = sx(s.x), y = sy(s.y), w = TILE * .35f;
    dl.line(x - w, y, x + w, y); dl.line(x - w, y + h, x + w, y + h);
    dl.line(x - w * .6f, y, x + w * .6f, y + h / 2); dl.line(x + w * .6f, y + h / 2, x - w * .6f, y + h);
  }
  for (int i = 0; i < nrings; i++) {
    const Ring &g = ringList[i];
    if (g.got || !vis(g.x)) continue;
    dl.ellipse(sx(g.x), sy(g.y), .004f + .03f * fabsf(cosf(t * 3 + g.ph)), .03f);   // spinning: only the width changes
  }
  for (int i = 0; i < nchecks; i++) {
    const Check &c = checks[i];
    if (!vis(c.x)) continue;
    float x = sx(c.x), y = sy(c.y), fy = c.on ? y + .18f : y + .06f;
    dl.line(x, y, x, y + .2f); dl.line(x, fy, x + .07f, fy - .025f); dl.line(x + .07f, fy - .025f, x, fy - .05f);
  }
  if (hasGoal && vis(goalX)) {
    float x = sx(goalX), y = sy(goalY); int k = (int)floorf(t * 12) & 7;
    dl.circle(x, y, .1f, (uint8_t)((0x0F << k | 0x0F >> (8 - k)) & 255));   // the lit half spins
    dl.circle(x, y, .05f + .01f * sinf(t * 6));
  }
  for (int i = 0; i < nenemies; i++) {
    const Enemy &e = enemies[i];
    if (!e.alive || !vis(e.x)) continue;
    float x = sx(e.x), y = sy(e.y) + .045f;
    dl.circle(x, y, .035f);
    for (int k = 0; k < 4; k++) {
      float a = e.rot + k * HALF_PI;
      dl.line(x + cosf(a) * .035f, y + sinf(a) * .035f, x + cosf(a) * .06f, y + sinf(a) * .06f);
    }
    dl.circle(x + signf(e.vx) * .012f, y + .008f, .008f);
  }
  if (state != DEAD && state != OVER) {
    float x = sx(p.x), y = sy(p.y), rx = .045f, ry = .042f;
    if (p.squash > 0) { rx = .056f; ry = .034f; } else if (!p.onGround) { rx = .038f; ry = .05f; }
    float by = y + .025f + ry;
    dl.ellipse(x, by, rx, ry);
    dl.circle(x + p.face * rx * .45f, by + ry * .3f, .01f);
    if (p.onGround && fabsf(p.vx) > .1f) {
      float s = sinf(p.walk) * .025f;
      dl.line(x, y + .028f, x + s, y); dl.line(x, y + .028f, x - s, y);
    } else {
      dl.line(x - .01f, y + .028f, x - .022f, y + .008f); dl.line(x + .01f, y + .028f, x + .022f, y + .008f);
    }
  }
  for (int i = 0; i < nfx; i++) {
    const Fx &f = fx[i];
    float k = f.t / f.life, x = sx(f.x), y = sy(f.y);
    uint8_t mask = 0; for (int j = 0; j < 8; j++) if (rnd01() > k) mask |= 1 << j;
    dl.circle(x, y, f.r * (.4f + 1.8f * k), mask);
    for (int j = 0; j < f.n; j++) {
      float a = f.a + (float)j / f.n * TAU, r0 = f.r * (.6f + 2.4f * k);
      dl.line(x + cosf(a) * r0, y + sinf(a) * r0, x + cosf(a) * (r0 + .03f), y + sinf(a) * (r0 + .03f));
    }
  }
  // HUD: score, rings, lives
  char buf[24];
  snprintf(buf, sizeof buf, "%06d", score % 1000000); dl.text(buf, -.5f, .88f, .07f);
  dl.circle(.2f, .88f, .025f);
  snprintf(buf, sizeof buf, "%02d", rings % 100); dl.text(buf, .32f, .88f, .07f);
  dl.ellipse(.6f, .895f, .028f, .026f); dl.circle(.612f, .9f, .006f);
  dl.line(.595f, .869f, .585f, .852f); dl.line(.605f, .869f, .615f, .852f);
  snprintf(buf, sizeof buf, "X%d", lives > 0 ? lives : 0); dl.text(buf, .72f, .88f, .07f);
  if (state == ATTRACT) {
    dl.text("BEAM RUNNER", 0, .5f, .14f);
    if ((int)floorf(t * 1.5f) % 2 == 0) dl.text("PRESS JUMP", 0, .3f, .08f);
  } else if (state == OVER) dl.text("GAME OVER", 0, .4f, .13f);
  else if (state == CLEAR) dl.text("LEVEL CLEAR", 0, .4f, .12f);
  else if (levelT < 2.2f) { snprintf(buf, sizeof buf, "%d %s", li + 1, LEVELS[li].name); dl.text(buf, 0, .45f, .09f); }
}
