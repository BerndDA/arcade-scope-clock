// 3D sculpture: a rotatable object to find the orbit budget's limit
//
// The circle generator draws ellipses only with horizontal and vertical axes. A horizontal
// circle stays such an ellipse when the object turns about its vertical axis or tips towards
// the viewer, so it costs one orbit. Anything else (meridians, the knot's tube) has to be
// drawn as a chain of lines, one orbit or more each. Parallel projection keeps the rings exact.
'use strict';

const sculpt = { yaw: .6, pitch: .45, vyaw: 0, vpitch: 0, idle: 0, cost: { rings: 0, lines: 0, ringOrbits: 0, lineOrbits: 0 } };
const SCULPT_MAX_DETAIL = 20;

// Rotate a point: yaw about the vertical axis, then pitch about the horizontal one. Viewer looks along +z.
function sculptRot(x, y, z) {
  const cy = Math.cos(sculpt.yaw), sy = Math.sin(sculpt.yaw), cp = Math.cos(sculpt.pitch), sp = Math.sin(sculpt.pitch);
  const x1 = x * cy - z * sy, z1 = x * sy + z * cy;
  return [x1, y * cp - z1 * sp, y * sp + z1 * cp];   // screen x, screen y, depth (smaller is nearer)
}

// A horizontal ring (radius r at height y): one axis-aligned ellipse. With hideBack, octants whose
// middle lies behind the surface are blanked; visible(θ) says whether the ring's point at angle θ shows.
function sculptRing(dl, y, r, visible) {
  const p = sculpt.pitch, cp = Math.cos(p), sp = Math.sin(p);
  const cy = y * cp, ry = Math.max(1e-4, r * Math.abs(sp));
  let mask = 0xFF;
  if (visible) {
    mask = 0;
    for (let k = 0; k < 8; k++) {
      const ph = (k + .5) * OCT;                              // octant middle: screen (−cos φ, sin φ)
      const c = -Math.cos(ph), s = -Math.sin(ph) * Math.sign(sp || 1);   // the ring angle θ that lands there (yaw doesn't change a ring)
      if (visible(Math.atan2(s, c))) mask |= 1 << k;
    }
  }
  if (!mask) return;
  const n0 = dl.items.length;
  dl.ellipse(0, cy, r, ry, mask);
  sculpt.cost.rings++; sculpt.cost.ringOrbits += dl.items.slice(n0).reduce((a, it) => a + it.orbits, 0);
}
// Ring point at angle θ before rotation, with yaw undone, so visibility tests can use sculptRot
const ringPoint = (y, r, th) => { const a = th - sculpt.yaw; return [r * Math.cos(a), y, r * Math.sin(a)]; };

// A chain of 3D points as lines; hide(x, y, z) skips segments behind the surface
function sculptChain(dl, pts, hide) {
  const n0 = dl.items.length;
  for (let i = 1; i < pts.length; i++) {
    const a = pts[i - 1], b = pts[i];
    if (hide && hide((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, (a[2] + b[2]) / 2)) continue;
    const pa = sculptRot(...a), pb = sculptRot(...b);
    dl.line(pa[0], pa[1], pb[0], pb[1]);
    sculpt.cost.lines++;
  }
  sculpt.cost.lineOrbits += dl.items.slice(n0).reduce((s, it) => s + it.orbits, 0);
}

// ---- Objects -----------------------------------------------------------------------------------
function sculptGlobe(dl, d) {
  const R = .62, nLat = 2 + d, nMer = 2 + d;
  const behind = (x, y, z) => sculptRot(x, y, z)[2] > 1e-6;   // on a sphere: back half has positive depth
  // Latitude rings, cheap
  for (let i = 1; i <= nLat; i++) {
    const lat = -HALF_PI + i * Math.PI / (nLat + 1), y = R * Math.sin(lat), r = R * Math.cos(lat);
    sculptRing(dl, y, r, S.sculHide ? th => !behind(...ringPoint(y, r, th)) : null);
  }
  // Outline: in parallel projection a sphere's silhouette is a circle, one orbit
  dl.circle(0, 0, R); sculpt.cost.rings++; sculpt.cost.ringOrbits += 1;
  // Meridians, expensive: tilted ellipses on the screen, so line chains
  if (S.sculMer) for (let j = 0; j < nMer; j++) {
    const lon = j * Math.PI / nMer, pts = [];
    for (let k = 0; k <= 32; k++) { const a = k / 32 * TAU; pts.push([R * Math.cos(a) * Math.cos(lon), R * Math.sin(a), R * Math.cos(a) * Math.sin(lon)]); }
    sculptChain(dl, pts, S.sculHide ? behind : null);
  }
}

function sculptVase(dl, d) {
  const prof = t => .16 + .2 * Math.sin(t * 2.6 + .3) ** 2 + .1 * t;   // radius over height parameter t in 0…1
  const yOf = t => -.62 + 1.24 * t, n = 4 + 3 * d;
  // Visible if the surface normal faces the viewer; the profile's slope is ignored, close enough
  const facing = (x, y, z) => sculptRot(x, 0, z)[2] > 1e-6;
  for (let i = 0; i <= n; i++) {
    const t = i / n, y = yOf(t), r = prof(t);
    sculptRing(dl, y, r, S.sculHide && i > 0 && i < n ? th => !facing(...ringPoint(y, r, th)) : null);
  }
  if (S.sculMer) for (let j = 0; j < 2 + d; j++) {
    const a = j / (2 + d) * TAU, pts = [];
    for (let k = 0; k <= 24; k++) { const t = k / 24, r = prof(t); pts.push([r * Math.cos(a), yOf(t), r * Math.sin(a)]); }
    sculptChain(dl, pts, S.sculHide ? facing : null);
  }
}

// Trefoil knot as a triangular wire tube: 6 lines per step along the curve
function sculptKnot(dl, d) {
  const N = 8 * d, s = .17, tube = .09;
  const C = t => [s * (Math.sin(t) + 2 * Math.sin(2 * t)), s * (Math.cos(t) - 2 * Math.cos(2 * t)), -s * Math.sin(3 * t)];
  // Cross-sections along the curve, the frame carried along so it doesn't twist
  const rings = [];
  let nrm = null;
  for (let i = 0; i <= N; i++) {
    const t = i / N * TAU, p = C(t), q = C(t + 1e-3);
    let T = [q[0] - p[0], q[1] - p[1], q[2] - p[2]]; const tl = Math.hypot(...T); T = T.map(v => v / tl);
    if (!nrm) nrm = Math.abs(T[2]) < .9 ? [0, 0, 1] : [1, 0, 0];
    const dot = nrm[0] * T[0] + nrm[1] * T[1] + nrm[2] * T[2];
    let n = [nrm[0] - dot * T[0], nrm[1] - dot * T[1], nrm[2] - dot * T[2]]; const nl = Math.hypot(...n); n = n.map(v => v / nl); nrm = n;
    const b = [T[1] * n[2] - T[2] * n[1], T[2] * n[0] - T[0] * n[2], T[0] * n[1] - T[1] * n[0]];
    rings.push([0, 1, 2].map(k => { const a = k / 3 * TAU + i / N * 3 * TAU / 3; return [0, 1, 2].map(c => p[c] + tube * (Math.cos(a) * n[c] + Math.sin(a) * b[c])); }));
  }
  for (let k = 0; k < 3; k++) sculptChain(dl, rings.map(r => r[k]));                 // the three rails
  for (let i = 0; i < N; i++) { const r = rings[i]; sculptChain(dl, [r[0], r[1], r[2], r[0]]); }   // the rungs
}

// ---- Scene ----------------------------------------------------------------------------------------
function sceneSculpt(dl, dt) {
  // Turning: arrows or A/D/W/S, or a gamepad's left stick; it turns slowly by itself when left alone
  const pads = navigator.getGamepads ? [...navigator.getGamepads()].filter(Boolean) : [];
  const ax = pads.length ? pads[0].axes[0] || 0 : 0, ay = pads.length ? pads[0].axes[1] || 0 : 0;
  const ix = (keys.has('arrowright') || keys.has('d') ? 1 : 0) - (keys.has('arrowleft') || keys.has('a') ? 1 : 0) + (Math.abs(ax) > .2 ? ax : 0);
  const iy = (keys.has('arrowup') || keys.has('w') ? 1 : 0) - (keys.has('arrowdown') || keys.has('s') ? 1 : 0) - (Math.abs(ay) > .2 ? ay : 0);
  sculpt.idle = ix || iy ? 0 : sculpt.idle + dt;
  const k = 1 - Math.exp(-dt * 8);
  sculpt.vyaw += ((ix ? ix * 2 : sculpt.idle > 2 ? .35 : 0) - sculpt.vyaw) * k;
  sculpt.vpitch += (iy * 1.5 - sculpt.vpitch) * k;
  sculpt.yaw = (sculpt.yaw + sculpt.vyaw * dt) % TAU;
  sculpt.pitch = clamp(sculpt.pitch + sculpt.vpitch * dt, -HALF_PI + .02, HALF_PI - .02);

  sculpt.cost = { rings: 0, lines: 0, ringOrbits: 0, lineOrbits: 0 };
  const d = clamp(Math.round(S.sculDetail), 1, SCULPT_MAX_DETAIL);
  if (S.sculObj === 'vase') sculptVase(dl, d);
  else if (S.sculObj === 'knot') sculptKnot(dl, d);
  else sculptGlobe(dl, d);

  const o = dl.items.reduce((s, it) => s + it.orbits, 0);
  dl.text(`${o} ORBITS`, 0, -.86, .065);
  if (o > ORBITS_PER_FRAME) dl.text('OVER BUDGET', 0, .86, .075);
  sculptInfo();
}

// ---- Panel ------------------------------------------------------------------------------------------
const sculptInfoEl = document.getElementById('sculInfo');
let sculptInfoT = 0;
function sculptInfo() {
  const now = performance.now();
  if (now - sculptInfoT < 250) return;
  sculptInfoT = now;
  const c = sculpt.cost;
  sculptInfoEl.textContent = `Detail ${S.sculDetail}: ${c.rings} rings and ellipses (${c.ringOrbits} orbits), ` +
    `${c.lines} lines (${c.lineOrbits} orbits).`;
}
function sculptDetail(dv) {
  S.sculDetail = clamp(S.sculDetail + dv, 1, SCULPT_MAX_DETAIL);
  document.getElementById('sculDetailVal').textContent = S.sculDetail;
}
segGroup('sculObj', 'sculObj');
document.getElementById('sculLess').onclick = () => sculptDetail(-1);
document.getElementById('sculMore').onclick = () => sculptDetail(1);
const sculMerEl = document.getElementById('sculMer'), sculHideEl = document.getElementById('sculHide');
sculMerEl.checked = S.sculMer; sculHideEl.checked = S.sculHide;
sculMerEl.onchange = () => { S.sculMer = sculMerEl.checked; };
sculHideEl.onchange = () => { S.sculHide = sculHideEl.checked; };
sculptDetail(0);
addEventListener('keydown', e => {
  if (S.scene !== 'sculpt' || /^(INPUT|SELECT|TEXTAREA)$/.test(e.target.tagName)) return;
  if (e.key.startsWith('Arrow')) e.preventDefault();
  if (e.key === '+' || e.key === '=') sculptDetail(1);
  else if (e.key === '-') sculptDetail(-1);
  else if (e.key === 'm') { S.sculMer = sculMerEl.checked = !S.sculMer; }
  else if (e.key === 'h') { S.sculHide = sculHideEl.checked = !S.sculHide; }
  else if (e.key === '1' || e.key === '2' || e.key === '3') { S.sculObj = ['globe', 'vase', 'knot'][+e.key - 1]; document.querySelectorAll('#sculObj button').forEach(b => b.classList.toggle('on', b.dataset.v === S.sculObj)); }
  else return;
  saveHash();
});
