// Beam model: deflection per orbit with the circle generator's faults, slow-motion playback
'use strict';

// ---------------------------------------------------------------------------
// Beam: X/Y deflection for one shape at orbit phase φ, with the circle
// generator's faults applied
// ---------------------------------------------------------------------------
const imp = { quad: 0, dxy: 0, h3: 0, beta: 0, leak: 0 };
// unit, unitY: px per output unit (±1 = ±2.5 V) in X and Y; spot: the screen's scale for the beam's
// width and brightness (the same as unit on the scope and the DG7-32)
const view = { w: 1, h: 1, cx: 0, cy: 0, unit: 1, unitY: 1, spot: 1, dpr: 1 };
let bx = 0, by = 0;
function sq(t) { return Math.sin(t) + imp.h3 * Math.sin(3 * t); }   // filtered square wave
// The cosine filter (Q 20) follows a change of the square wave's phase slowly: its output is a
// phasor that runs to the new phase's with a time constant of Q / π orbits (200 µs). Orbit by
// orbit, the square wave takes the step the controller gives it (stream.c, dither: the phase's
// sixteenths carried on), so cosFilter gives each of an item's orbits the phasor at its start and
// its target: it.cf, four numbers an orbit, for a list shown over and over (two passes: the second
// starts where the first ended). Lines don't use it.
const COS_TAU = FILTER_Q / Math.PI;   // orbits
function cosFilter(items) {
  // A spiral's orbits (stream.c): their neighbours, for the sizes that run on
  items.forEach((it, i) => { if (it.spiral) { it.spPrev = i > 0 && items[i - 1].spiral ? items[i - 1] : null; it.spNext = items[i + 1] || it; } });
  let re = 0, im = 1, rem = 0;   // phase 0: a quarter orbit ahead of the sine
  const k = Math.exp(-1 / COS_TAU);
  for (let pass = 0; pass < 2; pass++)
    for (const it of items) {
      const n = Math.max(1, it.orbits), cf = it.cf = new Float32Array(4 * n);
      let moving = false;
      for (let r = 0; r < n; r++) {
        const v = (it.phase || 0) + rem, a = HALF_PI + (Math.floor(v / PHASE_SUB) % PHASE_STEPS) * TAU / PHASE_STEPS;
        rem = v % PHASE_SUB;
        const tr = Math.cos(a), ti = Math.sin(a);
        cf.set([re, im, tr, ti], 4 * r);
        if (Math.hypot(re - tr, im - ti) > 1e-3) moving = true;
        re = tr + (re - tr) * k; im = ti + (im - ti) * k;
      }
      it.cfMoving = moving;
    }
}
// Its orbits differ from one another: the filter still settles, or dithers
const settling = it => it.cf !== undefined && it.mux === MUX_COS && it.cfMoving;
// A spiral's orbit: the DACs load where an axis crosses zero, that axis (stream.c, spiral_spi): X at
// the top (this orbit's size) and the bottom (half way to the next's), Y at the right (a quarter) and
// the left (three quarters). Before the top, the last orbit's sizes: its last quarter.
const lerp = (a, b, k) => a + (b - a) * k;
function spiralAmp(it, phi) {
  const p = it.spPrev, n = it.spNext;
  const ax = phi < HALF_PI ? (p ? lerp(p.ax, it.ax, .5) : it.ax) : phi < 3 * HALF_PI ? it.ax : lerp(it.ax, n.ax, .5);
  const ay = phi < Math.PI ? (p ? lerp(p.ay, it.ay, .75) : it.ay) : lerp(it.ay, n.ay, .25);
  return [ax, ay];
}
// rep: which of the item's orbits
function beamAt(it, phi, rep = 0) {
  const th = phi - HALF_PI;
  let ax = it.ax, ay = it.ay;
  if (it.spiral) { const ph = ((phi % TAU) + TAU) % TAU; [ax, ay] = spiralAmp(it, ph); }
  const X = ax * sq(th);
  let Y = 0;
  if (it.mux === MUX_COS) {
    let g = 1, a = HALF_PI + (it.phase || 0) * TAU / (PHASE_STEPS * PHASE_SUB);
    if (it.cf) {
      const o = 4 * Math.min(rep, it.cf.length / 4 - 1), c = it.cf, k = Math.exp(-((phi - imp.beta) / TAU) / COS_TAU);
      const re = c[o + 2] + (c[o] - c[o + 2]) * k, im = c[o + 3] + (c[o + 1] - c[o + 3]) * k;
      g = Math.hypot(re, im); a = Math.atan2(im, re);
    }
    Y = ay * g * sq(th + a + imp.quad - imp.dxy);
  }
  else if (it.mux === MUX_SIN) Y = it.ay * sq(th - imp.dxy);
  else if (it.mux === MUX_NSIN) Y = -it.ay * sq(th - imp.dxy);
  bx = view.cx + (it.cx + X) * view.unit;
  by = view.cy - (it.cy + Y) * view.unitY;
}

// Segment buffer: x0, y0, x1, y1 (device px), energy
let segData = new Float32Array(5 * 65536), segCount = 0;
function emit(x0, y0, x1, y1, e) {
  if (segCount * 5 + 5 > segData.length) { const n = new Float32Array(segData.length * 2); n.set(segData); segData = n; }
  const o = segCount++ * 5;
  segData[o] = x0; segData[o + 1] = y0; segData[o + 2] = x1; segData[o + 3] = y1; segData[o + 4] = e;
}

// Lit at phase m (0..TAU from octant 0's start)? An octant mask, or a line's window
// (scope.h, SCOPE_WIN_MAX: a mask of 1..16 lights that many of 64 steps each side of step 48)
const isWindow = it => it.mux !== MUX_COS && it.mask >= 1 && it.mask <= 16;
function litAt(it, m) {
  if (it.spiral && !it.spPrev && m < HALF_PI) return 0;   // a spiral's first orbit: dark up to its first load
  if (isWindow(it)) { const s = m / TAU * 64; return s >= 48 - it.mask && s < 48 + it.mask ? 1 : 0; }
  return (it.mask >> (Math.floor(m / OCT) & 7)) & 1;
}
// Segments per orbit: about 4 px each; a windowed line in whole steps (64 or a multiple), so its
// window starts and ends where the firmware's does
function orbitSegments(it) {
  const n = clamp(8 * Math.ceil(it.pathLen * view.unit / 32), 16, 512);
  return isWindow(it) ? Math.max(64, Math.ceil(n / 64) * 64) : n;
}

// Real time: one whole orbit per shape, weighted by its repeat count; each of them while the
// cosine filter still settles.
function emitOrbit(it, scale) {
  if (settling(it) && it.orbits > 1) {
    for (let r = 0; r < it.orbits; r++) emitOrbitRep(it, scale / it.orbits, r);
  } else emitOrbitRep(it, scale, 0);
}
function emitOrbitRep(it, scale, rep) {
  const n = it.n, dphi = TAU / n;
  beamAt(it, imp.beta, rep);
  let x0 = bx, y0 = by;
  for (let j = 0; j < n; j++) {
    beamAt(it, imp.beta + (j + 1) * dphi, rep);
    const lit = litAt(it, (j + .5) * dphi);
    const e = scale / n * (lit ? 1 : imp.leak);
    if (e > 0) emit(x0, y0, bx, by, e);
    x0 = bx; y0 = by;
  }
}
function emitJump(a, b, scale) {
  if (!imp.leak || !a || !b) return;
  beamAt(a, 0); const x0 = bx, y0 = by;
  beamAt(b, 0);
  emit(x0, y0, bx, by, scale * imp.leak * .02);   // the summers slew in well under 1 µs
}

// Slow motion: the beam runs continuously through the display list.
const live = { dl: null, idx: 0, rep: 0, phi: 0, frameT: 0, simT: 0, headX: 0, headY: 0, headLit: false };
function liveReset() { live.dl = null; }
function liveNewFrame() {
  const dt = live.dl ? live.dl.frameS : FRAME_S;
  live.dl = buildFrame(dt);
  live.idx = 0; live.rep = 0; live.phi = 0; live.frameT = 0;
}
function liveAdvance(simDt, tau) {
  if (!live.dl) liveNewFrame();
  const tEnd = live.simT + simDt;
  let remaining = simDt, guard = 0;
  live.headLit = false;
  while (remaining > 1e-13 && guard++ < 400000) {
    const items = live.dl.items;
    if (live.idx >= items.length) {   // rest of the frame: beam blanked
      const left = live.dl.frameS - live.frameT;
      if (left <= remaining) { remaining -= left; live.simT += left; liveNewFrame(); continue; }
      live.frameT += remaining; live.simT += remaining; remaining = 0; break;
    }
    const it = items[live.idx], dphi = TAU / it.n;
    let target = imp.beta + (Math.floor((live.phi - imp.beta) / dphi + 1e-7) + 1) * dphi;
    if (target > TAU) target = TAU;
    const step = Math.min(target - live.phi, remaining / ORBIT_S * TAU);
    beamAt(it, live.phi, live.rep); const x0 = bx, y0 = by;
    beamAt(it, live.phi + step, live.rep);
    let m = (live.phi + step / 2 - imp.beta) % TAU; if (m < 0) m += TAU;
    const lit = litAt(it, m);
    const dt = step / TAU * ORBIT_S;
    live.simT += dt; live.frameT += dt; remaining -= dt; live.phi += step;
    const e = step / TAU * (lit ? 1 : imp.leak) * Math.exp(-(tEnd - live.simT) / tau) / tau;
    if (e > 0) emit(x0, y0, bx, by, e);
    live.headX = bx; live.headY = by; live.headLit = !!lit;
    if (live.phi >= TAU - 1e-9) {
      live.phi = 0;
      if (++live.rep >= it.orbits) {
        live.rep = 0; live.idx++;
        if (live.idx < items.length) emitJump(it, items[live.idx], Math.exp(-(tEnd - live.simT) / tau) / tau);
      }
    }
  }
}
