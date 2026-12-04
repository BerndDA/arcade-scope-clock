// Game 2: BEAM RUNNER, a jump and run with ASCII-map levels
'use strict';

// ---- Game 2: BEAM RUNNER, a jump and run.
// Maps: = solid, o ring, E walker, ^ spikes, S spring, C checkpoint, P start, F exit. 14 rows, any width.
const LEVELS = [
  { name: "FIRST LIGHT", map: [
    "",
    "",
    "",
    "",
    "",
    "                                                       o o o           o o o o",
    "                                                      ======          =========",
    "",
    "             o o                           o                                                o",
    "            =====  o               oo     o o   ======          o",
    "                                   ==                                                    ==",
    "  P   o o o             ^^   E ==  ==                    E         S       C     E    E====         E     F",
    "==================   ====================    ==================   =========================   ==================",
    "==================   ====================    ==================   =========================   ==================",
  ] },
  { name: "PHOSPHOR PEAKS", map: [
    "",
    "",
    "",
    "",
    "",
    "",
    "                                   oo                                           oo",
    "                      oo          ====                                                                     o",
    "                     ====     E           oo                  oo                ==                               F",
    "               oo           ====         ====                ====               ==                      ==   ========",
    "              ====                                                              ==           o        ====   ========",
    "  P  o o                                          C   E  ^^    E               S==        E     E   ======   ========",
    "===========                                     =======================    ==========================================",
    "===========                                     =======================    ==========================================",
  ] },
];
const TILE = .12, RUN_V = 1.0, GRAV = 4.5, JUMP_V = 1.95, SPRING_V = 2.9, PW = .07, PH = .1, LEVEL_Y0 = -.92;
const runner = {
  reset(attract) {
    Object.assign(this, { attract, state: attract ? 'attract' : 'play', score: 0, lives: 3, rings: 0, t: 0, jumpPrev: false, aiHold: 0 });
    this.load(0);
  },
  ev(name) { if (this.state !== 'attract') game.events.push(name); },
  load(i) {
    this.li = i % LEVELS.length;
    const src = LEVELS[this.li].map, W = Math.max(...src.map(r => r.length));
    this.map = src.map(r => r.padEnd(W, ' ')); this.W = W; this.R = this.map.length;
    Object.assign(this, { ringList: [], enemies: [], springs: [], checks: [], spikes: [], fx: [], levelT: 0, clearT: 0 });
    for (let r = 0; r < this.R; r++) for (let c = 0; c < W; c++) {
      const ch = this.map[r][c], x = (c + .5) * TILE, y = this.rowY(r);
      if (ch === 'o') this.ringList.push({ x, y: y + TILE / 2, ph: c * .7 });
      else if (ch === 'E') this.enemies.push({ x, y, vx: -.3, alive: true, rot: 0 });
      else if (ch === 'S') this.springs.push({ x, y, c, r, t: 0 });
      else if (ch === 'C') this.checks.push({ x, y, on: false });
      else if (ch === '^') this.spikes.push({ c, r });
      else if (ch === 'P') this.start = { x, y };
      else if (ch === 'F') this.goal = { x, y: y + .1 };
    }
    this.spawn = { ...this.start };
    this.buildEdges();
    this.respawn();
  },
  rowY(r) { return (this.R - 1 - r) * TILE; },
  rowOf(y) { return this.R - 1 - Math.floor(y / TILE); },
  tile(c, r) { return c < 0 || c >= this.W || r < 0 || r >= this.R ? ' ' : this.map[r][c]; },
  solid(c, r) { if (c < 0 || c >= this.W) return true; return this.tile(c, r) === '='; },
  solidAt(x, y) { return this.solid(Math.floor(x / TILE), this.rowOf(y)); },
  boxHits(x, y, test) {
    const c0 = Math.floor((x - PW / 2) / TILE), c1 = Math.floor((x + PW / 2 - 1e-6) / TILE);
    const r0 = this.rowOf(y + PH - 1e-6), r1 = this.rowOf(y);
    for (let r = r0; r <= r1; r++) for (let c = c0; c <= c1; c++) if (test(c, r)) return { c, r };
    return null;
  },
  buildEdges() {
    // only the outline of solid ground: every exposed tile edge, merged into long lines
    const E = [], W = this.W, R = this.R, s = (c, r) => c >= 0 && c < W && this.tile(c, r) === '=';
    for (let r = 0; r < R; r++) for (const [dr, yOff] of [[-1, TILE], [1, 0]]) {
      if (dr === 1 && r === R - 1) continue;
      let run = -1;
      for (let c = 0; c <= W; c++) {
        const e = c < W && s(c, r) && !s(c, r + dr);
        if (e && run < 0) run = c;
        if (!e && run >= 0) { const y = this.rowY(r) + yOff; E.push([run * TILE, y, c * TILE, y]); run = -1; }
      }
    }
    for (let c = 0; c < W; c++) for (const [dc, xOff] of [[-1, 0], [1, TILE]]) {
      let run = -1;
      for (let r = 0; r <= R; r++) {
        const e = r < R && s(c, r) && !s(c + dc, r);
        if (e && run < 0) run = r;
        if (!e && run >= 0) { const x = c * TILE + xOff; E.push([x, this.rowY(r - 1), x, this.rowY(run) + TILE]); run = -1; }
      }
    }
    this.edges = E;
  },
  respawn() {
    this.p = { x: this.spawn.x, y: this.spawn.y + .001, vx: 0, vy: 0, onGround: false, face: 1, squash: 0, coyote: 0, buf: 0, walk: 0 };
    this.cam = this.clampCam(this.p.x);
  },
  clampCam(x) { const w = this.W * TILE; return w <= 2 ? w / 2 : clamp(x, 1, w - 1); },
  ai() {
    const p = this.p, ahead = p.x + .16;
    const floor = x => [0, 1, 2, 3].some(k => this.solidAt(x, p.y - .05 - k * TILE));      // ground up to 3 tiles down
    let want = !floor(ahead) && !floor(ahead + TILE);                                         // a gap
    want ||= this.solidAt(p.x + .1, p.y + .05);                                              // a wall
    want ||= this.spikes.some(s => { const sx = (s.c + .5) * TILE - p.x; return sx > 0 && sx < .25 && Math.abs(this.rowY(s.r) - p.y) < .1; });
    want ||= this.enemies.some(e => e.alive && e.x - p.x > 0 && e.x - p.x < .32 && Math.abs(e.y - p.y) < .12);
    if (want && p.onGround && this.aiHold <= 0) this.aiHold = .4;
    this.aiHold -= 1 / 60;
    return { right: true, fire: this.aiHold > .05 };
  },
  die() {
    if (this.state === 'dead') return;
    this.prevState = this.state; this.state = 'dead'; this.deadT = 0; this.ev('die');
    this.fx.push({ x: this.p.x, y: this.p.y + .05, r: .06, t: 0, life: .8, n: 6, a: 0 });
  },
  update(dt, input) {
    this.t += dt; this.levelT += dt;
    const inp = this.state === 'attract' ? this.ai() : input;
    const jump = !!inp.fire, edge = jump && !this.jumpPrev; this.jumpPrev = jump;
    if (this.state === 'attract' && input.fire && !this.firePrev) { this.reset(false); this.ev('start'); this.firePrev = true; return; }
    this.firePrev = !!input.fire;
    for (const f of this.fx) f.t += dt;
    this.fx = this.fx.filter(f => f.t < f.life);
    for (const s of this.springs) s.t = Math.max(0, s.t - dt);
    for (const e of this.enemies) {
      if (!e.alive) continue;
      e.rot += dt * 4;
      const nx = e.x + e.vx * dt, front = nx + Math.sign(e.vx) * .05;
      if (this.solidAt(front, e.y + .04) || !this.solidAt(front, e.y - .02)) e.vx = -e.vx; else e.x = nx;
    }
    if (this.state === 'over') {
      this.overT += dt;
      if (this.overT > 1.5 && edge) { this.reset(false); this.ev('start'); }
      else if (this.overT > 8) this.reset(true);
      return;
    }
    if (this.state === 'dead') {
      if ((this.deadT += dt) > 1.3) {
        if (this.prevState === 'attract') { this.state = 'attract'; this.respawn(); }
        else if (--this.lives <= 0) { this.state = 'over'; this.overT = 0; }
        else { this.state = 'play'; this.respawn(); }
      }
      return;
    }
    if (this.state === 'clear') {
      if ((this.clearT += dt) > 2.5) { const st = this.attract ? 'attract' : 'play'; this.load(this.li + 1); this.state = st; }
      return;
    }
    const p = this.p;
    // run and jump: acceleration, coyote time, jump buffer, short hops when jump is released
    const ax = inp.left && !inp.right ? -1 : inp.right && !inp.left ? 1 : 0;
    if (ax) p.face = ax;
    p.vx += (ax * RUN_V - p.vx) * Math.min(1, dt * (p.onGround ? 12 : 5));
    p.coyote = p.onGround ? .09 : p.coyote - dt;
    p.buf = edge ? .12 : p.buf - dt;
    if (p.buf > 0 && p.coyote > 0) { p.vy = JUMP_V; p.buf = 0; p.coyote = 0; p.onGround = false; p.jumping = true; this.ev('jump'); }
    if (p.vy <= 0) p.jumping = false;
    p.vy -= GRAV * dt * (p.vy > 0 && p.jumping && !jump ? 2.5 : 1);   // release jump early for a short hop
    p.vy = Math.max(p.vy, -3.5);
    const solid = (c, r) => this.solid(c, r);
    const steps = 2;
    p.onGround = false;
    for (let k = 0; k < steps; k++) {
      p.x += p.vx * dt / steps;
      if (this.boxHits(p.x, p.y, solid)) {
        p.x = p.vx > 0 ? Math.floor((p.x + PW / 2) / TILE) * TILE - PW / 2 - 1e-4 : (Math.floor((p.x - PW / 2) / TILE) + 1) * TILE + PW / 2 + 1e-4;
        p.vx = 0;
      }
      const vy0 = p.vy;
      p.y += p.vy * dt / steps;
      if (this.boxHits(p.x, p.y, solid)) {
        if (p.vy < 0) { p.y = (Math.floor(p.y / TILE) + 1) * TILE; p.onGround = true; if (vy0 < -1.2) p.squash = .12; }
        else p.y = Math.floor((p.y + PH) / TILE) * TILE - PH - 1e-4;
        p.vy = 0;
      }
    }
    if (!p.onGround && p.vy <= 0 && this.boxHits(p.x, p.y - .003, solid)) p.onGround = true;
    p.squash = Math.max(0, p.squash - dt);
    if (p.onGround && Math.abs(p.vx) > .1) p.walk += dt * Math.abs(p.vx) * 22;
    // things to touch
    const sp = this.boxHits(p.x, p.y, (c, r) => this.tile(c, r) === '^' && p.y < this.rowY(r) + TILE * .5);
    if (sp) { this.die(); return; }
    for (const s of this.springs) {
      if (Math.abs(p.x - s.x) < TILE * .5 + PW / 2 && p.y < s.y + TILE * .6 && p.y + PH > s.y && p.vy <= 0) {
        p.vy = SPRING_V; p.onGround = false; p.jumping = false; s.t = .25; this.ev('spring');
      }
    }
    for (const g of this.ringList) {
      if (!g.got && Math.abs(p.x - g.x) < .07 && Math.abs(p.y + .05 - g.y) < .08) { g.got = true; this.rings++; this.score += 10; this.ev('ring'); }
    }
    for (const c of this.checks) if (!c.on && Math.abs(p.x - c.x) < .08 && Math.abs(p.y - c.y) < .15) { c.on = true; this.spawn = { x: c.x, y: c.y }; this.ev('check'); }
    for (const e of this.enemies) {
      if (!e.alive || Math.abs(p.x - e.x) > .07 || p.y > e.y + .09 || p.y + PH < e.y) continue;
      if (p.vy < 0 && p.y > e.y + .035) {
        e.alive = false; p.vy = 1.3; p.jumping = false; this.score += 100; this.ev('stomp');
        this.fx.push({ x: e.x, y: e.y + .045, r: .04, t: 0, life: .45, n: 4, a: e.rot });
      } else { this.die(); return; }
    }
    if (p.y < -.25) { this.die(); return; }
    const g = this.goal;
    if (g && Math.abs(p.x - g.x) < .09 && Math.abs(p.y + .05 - g.y) < .14) {
      this.state = 'clear'; this.clearT = 0; this.score += 500 + 50 * Math.max(0, 60 - Math.floor(this.levelT)); this.ev('clear');
    }
    this.cam += (this.clampCam(p.x + p.face * .25) - this.cam) * Math.min(1, dt * 3);
  },
  draw(dl) {
    const cam = this.cam, X0 = cam - 1.15, X1 = cam + 1.15;
    const sx = x => x - cam, sy = y => y + LEVEL_Y0, vis = x => x > X0 && x < X1;
    for (const [x0, y0, x1, y1] of this.edges) {
      if (y0 === y1) { const a = Math.max(x0, X0), b = Math.min(x1, X1); if (b - a > .005) dl.line(sx(a), sy(y0), sx(b), sy(y1)); }
      else if (vis(x0)) dl.line(sx(x0), sy(Math.max(y0, -.1)), sx(x1), sy(y1));
    }
    for (const s of this.spikes) {
      const x = s.c * TILE; if (!vis(x)) continue;
      const y = sy(this.rowY(s.r));
      for (let k = 0; k < 2; k++) { const a = sx(x + k * TILE / 2); dl.line(a, y, a + TILE / 4, y + TILE * .45); dl.line(a + TILE / 4, y + TILE * .45, a + TILE / 2, y); }
    }
    for (const s of this.springs) {
      if (!vis(s.x)) continue;
      const h = TILE * (s.t > 0 ? .3 : .55), x = sx(s.x), y = sy(s.y), w = TILE * .35;
      dl.line(x - w, y, x + w, y); dl.line(x - w, y + h, x + w, y + h);
      dl.line(x - w * .6, y, x + w * .6, y + h / 2); dl.line(x + w * .6, y + h / 2, x - w * .6, y + h);
    }
    for (const g of this.ringList) {
      if (g.got || !vis(g.x)) continue;
      dl.ellipse(sx(g.x), sy(g.y), .004 + .03 * Math.abs(Math.cos(this.t * 3 + g.ph)), .03);   // spinning: only the width changes
    }
    for (const c of this.checks) {
      if (!vis(c.x)) continue;
      const x = sx(c.x), y = sy(c.y), fy = c.on ? y + .18 : y + .06;
      dl.line(x, y, x, y + .2); dl.line(x, fy, x + .07, fy - .025); dl.line(x + .07, fy - .025, x, fy - .05);
    }
    if (this.goal && vis(this.goal.x)) {
      const x = sx(this.goal.x), y = sy(this.goal.y), k = Math.floor(this.t * 12) & 7;
      dl.circle(x, y, .1, (0x0F << k | 0x0F >> (8 - k)) & 255);          // the lit half spins: octant blanking at work
      dl.circle(x, y, .05 + .01 * Math.sin(this.t * 6));
    }
    for (const e of this.enemies) {
      if (!e.alive || !vis(e.x)) continue;
      const x = sx(e.x), y = sy(e.y) + .045;
      dl.circle(x, y, .035);
      for (let k = 0; k < 4; k++) { const a = e.rot + k * HALF_PI; dl.line(x + Math.cos(a) * .035, y + Math.sin(a) * .035, x + Math.cos(a) * .06, y + Math.sin(a) * .06); }
      dl.circle(x + Math.sign(e.vx) * .012, y + .008, .008);
    }
    if (this.state !== 'dead' && this.state !== 'over') {
      const p = this.p, x = sx(p.x), y = sy(p.y);
      let rx = .045, ry = .042;
      if (p.squash > 0) { rx = .056; ry = .034; } else if (!p.onGround) { rx = .038; ry = .05; }
      const by = y + .025 + ry;
      dl.ellipse(x, by, rx, ry);
      dl.circle(x + p.face * rx * .45, by + ry * .3, .01);
      if (p.onGround && Math.abs(p.vx) > .1) {
        const s = Math.sin(p.walk) * .025;
        dl.line(x, y + .028, x + s, y); dl.line(x, y + .028, x - s, y);
      } else {
        dl.line(x - .01, y + .028, x - .022, y + .008); dl.line(x + .01, y + .028, x + .022, y + .008);
      }
    }
    for (const f of this.fx) {
      const k = f.t / f.life, x = sx(f.x), y = sy(f.y);
      let mask = 0; for (let i = 0; i < 8; i++) if (Math.random() > k) mask |= 1 << i;
      dl.circle(x, y, f.r * (.4 + 1.8 * k), mask);
      for (let i = 0; i < f.n; i++) { const a = f.a + i / f.n * TAU, r0 = f.r * (.6 + 2.4 * k); dl.line(x + Math.cos(a) * r0, y + Math.sin(a) * r0, x + Math.cos(a) * (r0 + .03), y + Math.sin(a) * (r0 + .03)); }
    }
    // HUD
    dl.text(String(this.score).padStart(6, '0'), -.5, .88, .07);
    dl.circle(.2, .88, .025); dl.text(String(this.rings).padStart(2, '0'), .32, .88, .07);
    dl.ellipse(.6, .895, .028, .026); dl.circle(.612, .9, .006);
    dl.line(.595, .869, .585, .852); dl.line(.605, .869, .615, .852);
    dl.text('X' + Math.max(0, this.lives), .72, .88, .07);
    if (this.state === 'attract') {
      dl.text('BEAM RUNNER', 0, .5, .14);
      if (Math.floor(this.t * 1.5) % 2 === 0) dl.text('PRESS JUMP', 0, .3, .08);
    } else if (this.state === 'over') dl.text('GAME OVER', 0, .4, .13);
    else if (this.state === 'clear') dl.text('LEVEL CLEAR', 0, .4, .12);
    else if (this.levelT < 2.2) dl.text(`${this.li + 1} ${LEVELS[this.li].name}`, 0, .45, .09);
  },
};
