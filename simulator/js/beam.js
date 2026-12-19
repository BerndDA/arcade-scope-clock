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
function beamAt(it, phi) {
  const th = phi - HALF_PI;
  const X = it.ax * sq(th);
  let Y = 0;
  if (it.mux === MUX_COS) Y = it.ay * sq(th + HALF_PI + imp.quad - imp.dxy);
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
  if (isWindow(it)) { const s = m / TAU * 64; return s >= 48 - it.mask && s < 48 + it.mask ? 1 : 0; }
  return (it.mask >> (Math.floor(m / OCT) & 7)) & 1;
}
// Segments per orbit: about 4 px each; a windowed line in whole steps (64 or a multiple), so its
// window starts and ends where the firmware's does
function orbitSegments(it) {
  const n = clamp(8 * Math.ceil(it.pathLen * view.unit / 32), 16, 512);
  return isWindow(it) ? Math.max(64, Math.ceil(n / 64) * 64) : n;
}

// Real time: one whole orbit per shape, weighted by its repeat count.
function emitOrbit(it, scale) {
  const n = it.n, dphi = TAU / n;
  beamAt(it, imp.beta);
  let x0 = bx, y0 = by;
  for (let j = 0; j < n; j++) {
    beamAt(it, imp.beta + (j + 1) * dphi);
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
    beamAt(it, live.phi); const x0 = bx, y0 = by;
    beamAt(it, live.phi + step);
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
