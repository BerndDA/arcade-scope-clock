// Game 1: CORE GUARD (and the keyboard/gamepad state both games read)
'use strict';

// ---- Game: CORE GUARD. A turret circles the core, rocks fall in. ----
const keys = new Set();
const pad = { left: false, right: false, fire: false };
const octantOf = (x, y) => { let p = Math.atan2(y, -x); if (p < 0) p += TAU; return Math.floor(p / OCT) & 7; };
const wrapA = a => { while (a > Math.PI) a -= TAU; while (a < -Math.PI) a += TAU; return a; };
const rnd = (a, b) => a + Math.random() * (b - a);
const TURRET_R = .34, SHIELD_R = .17;

const game = {
  reset(attract) {
    Object.assign(this, { attract, state: attract ? 'attract' : 'play', score: 0, shield: 0xFF, turret: -HALF_PI,
      shots: [], rocks: [], fx: [], spawnT: .8, wave: 1, kills: 0, cool: 0, overT: 0, t: 0, alive: true, coreAlive: true, firePrev: false });
  },
  ai() {
    let best = null, bd = 1e9;
    for (const r of this.rocks) { const d = Math.hypot(r.x, r.y); if (d < bd && d < 1.25) { bd = d; best = r; } }
    if (!best) return {};
    const diff = wrapA(Math.atan2(best.y, best.x) - this.turret);
    return { left: diff > .05, right: diff < -.05, fire: Math.abs(diff) < .12 };
  },
  ev(name) { if (this.state !== 'attract') game.events.push(name); },
  boom(x, y, r, n = 4) { this.fx.push({ x, y, r, t: 0, life: .55, n, a: rnd(0, TAU) }); },
  update(dt, input) {
    this.t += dt;
    const fireEdge = input.fire && !this.firePrev; this.firePrev = input.fire;
    if (this.state === 'attract' && fireEdge) { this.reset(false); this.ev('start'); return; }
    if (this.state === 'over') {
      this.overT += dt;
      if (this.overT > 1.5 && fireEdge) { this.reset(false); this.ev('start'); return; }
      if (this.overT > (this.attract ? 3 : 10)) { this.reset(true); return; }
    }
    const inp = this.state === 'attract' ? this.ai() : this.state === 'play' ? input : {};
    if (inp.left) this.turret += 3.2 * dt;
    if (inp.right) this.turret -= 3.2 * dt;
    this.cool -= dt;
    if (inp.fire && this.alive && this.cool <= 0 && this.shots.length < 5) {
      const c = Math.cos(this.turret), s = Math.sin(this.turret);
      this.shots.push({ x: c * (TURRET_R + .07), y: s * (TURRET_R + .07), vx: c * 1.6, vy: s * 1.6 });
      this.cool = .17; this.ev('shot');
    }
    for (const s of this.shots) { s.x += s.vx * dt; s.y += s.vy * dt; }
    this.shots = this.shots.filter(s => Math.hypot(s.x, s.y) < 1.5);

    this.spawnT -= dt;
    if (this.spawnT <= 0) {
      const a = rnd(0, TAU), sp = .1 + .015 * this.wave + rnd(0, .05), dev = rnd(-.35, .35);
      this.rocks.push({ x: Math.cos(a) * 1.45, y: Math.sin(a) * 1.45, vx: -Math.cos(a + dev) * sp, vy: -Math.sin(a + dev) * sp,
        r: .08, rot: rnd(0, TAU), spin: rnd(-3, 3) });
      this.spawnT = Math.max(.6, 2.6 - this.wave * .15) * rnd(.7, 1.3);
    }
    for (const r of this.rocks) {
      const d = Math.hypot(r.x, r.y) || 1;
      r.vx -= r.x / d * .02 * dt; r.vy -= r.y / d * .02 * dt;   // the core pulls
      r.x += r.vx * dt; r.y += r.vy * dt; r.rot += r.spin * dt;
    }
    // Shots against rocks
    const born = [];
    for (const r of this.rocks) {
      for (const s of this.shots) {
        if (!s.dead && Math.hypot(s.x - r.x, s.y - r.y) < r.r + .02) {
          s.dead = r.dead = true;
          if (this.state === 'play' || this.state === 'attract') this.score += r.r > .06 ? 20 : 50;
          this.boom(r.x, r.y, r.r); this.ev('explode');
          if (r.r > .06) {
            const d = Math.hypot(r.vx, r.vy) || 1, px = -r.vy / d * .12, py = r.vx / d * .12;
            for (const sg of [1, -1]) born.push({ x: r.x, y: r.y, vx: r.vx + px * sg, vy: r.vy + py * sg, r: .045, rot: r.rot, spin: rnd(-5, 5) });
          } else if (++this.kills % 12 === 0) {
            this.wave++; this.ev('wave');
            for (let k = 0; k < 8; k++) if (!(this.shield >> k & 1)) { this.shield |= 1 << k; break; }
          }
        }
      }
    }
    // Rocks against shield, core and turret
    for (const r of this.rocks) {
      if (r.dead) continue;
      const d = Math.hypot(r.x, r.y);
      if (this.coreAlive && d < SHIELD_R + r.r) {
        r.dead = true;
        const k = octantOf(r.x, r.y);
        if (this.shield >> k & 1) { this.shield &= ~(1 << k); this.boom(r.x, r.y, r.r); this.ev('shield'); }
        else { this.boom(0, 0, .2, 8); this.ev('bigboom'); this.coreAlive = false; this.alive = false; this.gameOver(); }
      } else if (this.alive && Math.hypot(r.x - Math.cos(this.turret) * TURRET_R, r.y - Math.sin(this.turret) * TURRET_R) < r.r + .04) {
        r.dead = true; this.alive = false; this.ev('bigboom');
        this.boom(r.x, r.y, r.r); this.boom(Math.cos(this.turret) * TURRET_R, Math.sin(this.turret) * TURRET_R, .12, 6);
        this.gameOver();
      }
    }
    this.shots = this.shots.filter(s => !s.dead);
    this.rocks = this.rocks.filter(r => !r.dead && Math.hypot(r.x, r.y) < 2).concat(born);
    for (const f of this.fx) f.t += dt;
    this.fx = this.fx.filter(f => f.t < f.life);
  },
  gameOver() { if (this.state !== 'over') { this.state = 'over'; this.overT = 0; } },
  draw(dl) {
    if (this.coreAlive) {
      dl.circle(0, 0, .055 + .01 * Math.sin(this.t * 6));
      if (this.shield) dl.circle(0, 0, SHIELD_R, this.shield);
    }
    if (this.alive) {
      const c = Math.cos(this.turret), s = Math.sin(this.turret);
      const tx = c * (TURRET_R + .07), ty = s * (TURRET_R + .07);
      const bx = c * (TURRET_R - .02), by = s * (TURRET_R - .02);
      const b1x = bx - s * .045, b1y = by + c * .045, b2x = bx + s * .045, b2y = by - c * .045;
      dl.line(b1x, b1y, tx, ty); dl.line(tx, ty, b2x, b2y); dl.line(b2x, b2y, b1x, b1y);
    }
    for (const s of this.shots) {
      const d = Math.hypot(s.vx, s.vy);
      dl.line(s.x, s.y, s.x - s.vx / d * .05, s.y - s.vy / d * .05);
    }
    for (const r of this.rocks) {
      if (Math.hypot(r.x, r.y) > 1.3) continue;
      dl.circle(r.x, r.y, r.r);
      const dx = Math.cos(r.rot) * r.r * .75, dy = Math.sin(r.rot) * r.r * .75;
      dl.line(r.x - dx, r.y - dy, r.x + dx, r.y + dy);
    }
    for (const f of this.fx) {
      const k = f.t / f.life;
      let mask = 0;
      for (let i = 0; i < 8; i++) if (Math.random() > k) mask |= 1 << i;   // the ring breaks up
      dl.circle(f.x, f.y, f.r * (.3 + 1.6 * k), mask);
      for (let i = 0; i < f.n; i++) {
        const a = f.a + i / f.n * TAU, r0 = f.r * (.5 + 2.2 * k), r1 = r0 + .03;
        dl.line(f.x + Math.cos(a) * r0, f.y + Math.sin(a) * r0, f.x + Math.cos(a) * r1, f.y + Math.sin(a) * r1);
      }
    }
    dl.text(String(this.score).padStart(5, '0'), 0, .9, .1);
    if (this.state === 'attract') {
      dl.text('CORE GUARD', 0, .66, .12);
      if (Math.floor(this.t * 1.5) % 2 === 0) dl.text('PRESS FIRE', 0, -.68, .09);
    } else if (this.state === 'over') {
      dl.text('GAME OVER', 0, -.62, .13);
    }
  },
};

game.events = [];
