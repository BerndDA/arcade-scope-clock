// Game 3: RING DIVER, a 3D tunnel flight
//
// Seen from inside, every tunnel ring is a plain circle: one orbit, with perspective
// only changing its radius and centre. A gate is a ring with octant blanking: the lit
// octants are wall, the dark ones the gap. The 8 lanes around the wall are the 8 octants.
'use strict';

const DV_F = .85;                 // focal length: screen = DV_F · world / depth
const DV_NEAR = .9, DV_FAR = 11;  // visible depth range (tunnel radius 1)
const DV_PZ = 1.1;                // the ship's depth in front of the camera
const DV_LANE_R = .78;            // the ship flies this far out from the tunnel axis
const DV_REPEAT = .14;            // s between lane steps while a key is held

const laneDir = p => { const ph = (p + .5) * OCT; return [-Math.cos(ph), Math.sin(ph)]; };   // centre of octant p
const lane8 = p => ((Math.round(p) % 8) + 8) % 8;
const laneDelta = (to, from) => (((to - from) % 8) + 12) % 8 - 4;   // shortest way round, -4 … 3
const CUBE_V = [[-1, -1, -1], [1, -1, -1], [1, 1, -1], [-1, 1, -1], [-1, -1, 1], [1, -1, 1], [1, 1, 1], [-1, 1, 1]];
const CUBE_E = [[0, 1], [1, 2], [2, 3], [3, 0], [4, 5], [5, 6], [6, 7], [7, 4], [0, 4], [1, 5], [2, 6], [3, 7]];

const diver = {
  reset(attract) {
    Object.assign(this, { attract, state: attract ? 'attract' : 'play', score: 0, lives: 3, t: 0, dist: 0, v: 4,
      p: 5, target: 5, holdT: 0, holdDir: 0, gates: [], cubes: [], nextGate: 8, gap: 5, passed: 0,
      deadT: 0, overT: 0, firePrev: false, curve: 0 });
  },
  ev(name) { if (this.state !== 'attract') game.events.push(name); },

  // Tunnel centre line in world units; the camera always looks along its tangent
  centre(d) { const a = this.curve; return [a * 2.4 * Math.sin(d / 7), a * 1.8 * Math.sin(d / 11 + 1)]; },
  project(x, y, z) {
    const D = this.dist, h = .01, c0 = this.centre(D), c = this.centre(D + z), c1 = this.centre(D + h);
    const ox = c[0] - c0[0] - z * (c1[0] - c0[0]) / h, oy = c[1] - c0[1] - z * (c1[1] - c0[1]) / h;
    return [DV_F * (x + ox) / z, DV_F * (y + oy) / z];
  },

  gapWidth() { return this.passed < 8 ? 3 : this.passed < 20 ? 2 : Math.random() < .6 ? 1 : 2; },
  spawn() {
    // A new gate near the far end, its gap reachable from the last one
    while (this.nextGate < this.dist + DV_FAR + 1) {
      const w = this.gapWidth();
      this.gap = (this.gap + Math.round(rnd(-3, 3)) + 8) % 8;
      let mask = 0xFF;
      for (let k = 0; k < w; k++) mask &= ~(1 << ((this.gap + k) % 8));
      this.gates.push({ d: this.nextGate, mask, g0: this.gap, w });
      // A cube halfway to the next gate, in a lane between the two gaps
      const spacing = this.v * Math.max(.8, 1.4 - this.passed * .015);   // seconds between gates
      if (Math.random() < .7) this.cubes.push({ d: this.nextGate + spacing / 2, lane: (this.gap + Math.round(rnd(-2, 2)) + 8) % 8, a: rnd(0, TAU) });
      this.nextGate += spacing;
    }
  },

  ai() {
    // Steer for the nearest open lane of the next gate, else for the next cube
    const z = d => d - this.dist;
    const g = this.gates.find(g => z(g.d) > DV_PZ - .2);
    let want = null;
    if (g && z(g.d) < 9) {
      let best = 99;
      for (let k = 0; k < 8; k++) if (!(g.mask >> k & 1)) {
        const dk = laneDelta(k, this.target);
        if (Math.abs(dk) < Math.abs(best)) best = dk;
      }
      want = best;
    } else {
      const c = this.cubes.find(c => z(c.d) > DV_PZ);
      if (c) want = laneDelta(c.lane, this.target);
    }
    if (!want) return {};
    return want > 0 ? { left: true } : { right: true };
  },

  update(dt, input) {
    this.t += dt;
    const inp = this.state === 'attract' ? this.ai() : input;
    const fireEdge = input.fire && !this.firePrev; this.firePrev = input.fire;
    if (this.state === 'attract' && fireEdge) { this.reset(false); this.ev('start'); return; }
    if (this.state === 'over') {
      this.overT += dt;
      if (this.overT > 1.5 && fireEdge) { this.reset(false); this.ev('start'); }
      else if (this.overT > 8) this.reset(true);
    }
    if (this.state === 'dead' && (this.deadT += dt) > 1.6) {
      if (this.attract) { this.state = 'attract'; }
      else if (--this.lives <= 0) { this.state = 'over'; this.overT = 0; }
      else this.state = 'play';
      this.gates = this.gates.filter(g => g.d - this.dist > 6);   // a clear stretch to start again
      this.cubes = this.cubes.filter(c => c.d - this.dist > 6);
    }
    const flying = this.state === 'play' || this.state === 'attract';

    // Steering: one lane per press, repeating while held. Right goes anticlockwise,
    // so at the bottom of the tunnel it moves the ship to the right.
    const dir = flying ? (inp.left ? 1 : 0) - (inp.right ? 1 : 0) : 0;
    if (dir !== this.holdDir) { this.holdDir = dir; this.holdT = 0; if (dir) this.target += dir; }
    else if (dir && (this.holdT += dt) >= DV_REPEAT) { this.holdT -= DV_REPEAT; this.target += dir; }
    const dp = this.target - this.p;
    this.p += Math.sign(dp) * Math.min(Math.abs(dp), dt * 14);

    if (this.state === 'dead') this.v *= Math.pow(.2, dt);
    else if (this.state !== 'over') this.v = Math.min(9, 4 + this.t * .05 + this.passed * .04);
    else this.v = 3;
    this.curve = Math.min(1, this.dist / 120);
    const before = this.dist;
    this.dist += this.v * dt;
    if (this.state === 'play') this.score += this.v * dt;
    this.spawn();

    // Things that pass the ship's depth this frame
    const at = this.dist + DV_PZ, was = before + DV_PZ, lane = lane8(this.p);
    for (const g of this.gates) {
      if (!(g.d > was && g.d <= at) || !flying) continue;
      if (g.mask >> lane & 1) { this.state = 'dead'; this.deadT = 0; this.ev('bigboom'); this.crash = this.project(...this.shipXY(), DV_PZ); }
      else { this.passed++; if (this.state === 'play') this.score += g.w === 1 ? 30 : 10; if (this.passed % 10 === 0) this.ev('wave'); }
    }
    for (const c of this.cubes) {
      if (c.got || !(c.d > was && c.d <= at) || !flying) continue;
      if (c.lane === lane) { c.got = true; if (this.state === 'play') this.score += 50; this.ev('ring'); }
    }
    this.gates = this.gates.filter(g => g.d - this.dist > DV_NEAR);
    this.cubes = this.cubes.filter(c => c.d - this.dist > DV_NEAR && !c.got);
  },
  shipXY() { const [x, y] = laneDir(this.p); return [x * DV_LANE_R, y * DV_LANE_R]; },

  draw(dl) {
    const D = this.dist;
    // Plain rings, one per world unit
    for (let d = Math.ceil(D + DV_NEAR); d < D + DV_FAR; d++) {
      const z = d - D, [cx, cy] = this.project(0, 0, z);
      dl.circle(cx, cy, DV_F / z);
    }
    // Gates: two arcs with the same mask make a thick wall, two short lines close the gap's edges
    for (const g of this.gates) {
      const z = g.d - D;
      if (z >= DV_FAR || z <= DV_NEAR) continue;
      const [cx, cy] = this.project(0, 0, z), r = DV_F / z;
      dl.circle(cx, cy, r, g.mask, 1.5); dl.circle(cx, cy, r * .8, g.mask, 1.5);
      for (const b of [g.g0, g.g0 + g.w]) {
        const ph = b * OCT, ux = -Math.cos(ph), uy = Math.sin(ph);
        dl.line(cx + ux * r * .8, cy + uy * r * .8, cx + ux * r, cy + uy * r);
      }
    }
    // Cubes: real 3D wireframes, spinning, in their lane
    for (const c of this.cubes) {
      const z0 = c.d - D;
      if (z0 >= DV_FAR - 1 || z0 <= DV_NEAR + .2) continue;
      const [lx, ly] = laneDir(c.lane), a = c.a + this.t * 2.2, b = this.t * 1.3, s = .14;
      const pts = CUBE_V.map(([x, y, z]) => {
        const x1 = x * Math.cos(a) - z * Math.sin(a), z1 = x * Math.sin(a) + z * Math.cos(a);
        const y1 = y * Math.cos(b) - z1 * Math.sin(b), z2 = y * Math.sin(b) + z1 * Math.cos(b);
        return this.project(lx * DV_LANE_R + x1 * s, ly * DV_LANE_R + y1 * s, z0 + z2 * s);
      });
      for (const [i, j] of CUBE_E) dl.line(pts[i][0], pts[i][1], pts[j][0], pts[j][1]);
    }
    // The ship, seen from behind: wings on the wall side, nose pointing down the tunnel
    if (this.state !== 'dead' && this.state !== 'over') {
      const [ux, uy] = laneDir(this.p), tx = -uy, ty = ux, R = DV_LANE_R;
      const P = (r, t, z) => this.project(ux * r + tx * t, uy * r + ty * t, z);
      const wl = P(R + .02, -.17, DV_PZ), wr = P(R + .02, .17, DV_PZ), nose = P(R - .08, 0, DV_PZ + .55), fin = P(R - .12, 0, DV_PZ + .05);
      dl.line(wl[0], wl[1], nose[0], nose[1]); dl.line(wr[0], wr[1], nose[0], nose[1]);
      dl.line(wl[0], wl[1], wr[0], wr[1]); dl.line(fin[0], fin[1], nose[0], nose[1]);
    } else if (this.state === 'dead' && this.crash) {
      const k = this.deadT / 1.6;
      for (let i = 0; i < 3; i++) dl.circle(this.crash[0], this.crash[1], .03 + k * (.12 + i * .1), i & 1 ? 0xAA : 0x55);
    }
    // HUD
    dl.text(String(Math.floor(this.score)).padStart(6, '0'), 0, .9, .07);
    if (this.state !== 'attract') dl.text('X' + Math.max(0, this.lives), .7, .9, .07);
    if (this.state === 'attract') {
      dl.text('RING DIVER', 0, .42, .14);
      if (Math.floor(this.t * 1.5) % 2 === 0) dl.text('PRESS FIRE', 0, .24, .08);
    } else if (this.state === 'over') dl.text('GAME OVER', 0, .35, .13);
  },
};
