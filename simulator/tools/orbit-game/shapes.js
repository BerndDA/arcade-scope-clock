// Sprite-to-orbit: the original game's picture as a list of shapes for the circle generator.
//   node shapes.js poses          every pose of Giana and the enemies as strokes: poses.png
//   node shapes.js stills         the captured scenes: still-<name>.png, with the orbit counts
//   node shapes.js film           the whole recorded run beside the original: film.mp4
//   ... --scope                   for a scope's +-1 (gain 0.74) instead of the DG7-74A
// Reads what capture.py put into build/orbit-game (game data: not in the repo).
const fs = require('fs'), path = require('path'), vm = require('vm'), { execFileSync } = require('child_process');
const ROOT = path.join(__dirname, '..', '..', '..'), DIR = path.join(ROOT, 'build', 'orbit-game');
const mem = fs.readFileSync(path.join(DIR, 'g.mem')), cap = JSON.parse(fs.readFileSync(path.join(DIR, 'cap.json')));

// ---------------------------------------------------------------- sprites to strokes
// layers: [{ptr, mc, col, dx, dy}], the first in front; returns {w, h, px: colour or -1}
const MC = [10, 2];
function composite(layers) {
  const w = 24, h = 24, px = new Int8Array(w * h).fill(-1);
  for (const l of [...layers].reverse())
    for (let y = 0; y < 21; y++) {
      const a = 0xC000 + l.ptr * 64 + 3 * y, v = mem[a] << 16 | mem[a + 1] << 8 | mem[a + 2];
      for (let x = 0; x < 24; x++) {
        const b = v >> (22 - (x & ~1)) & 3;
        const c = l.mc ? (b === 1 ? MC[0] : b === 3 ? MC[1] : b === 2 ? l.col : -1) : v >> (23 - x) & 1 ? l.col : -1;
        const X = x + (l.dx || 0), Y = y + (l.dy || 0);
        if (c >= 0 && X >= 0 && X < w && Y >= 0 && Y < h) px[Y * w + X] = c;
      }
    }
  return { w, h, px };
}
// Regions smaller than min pixels go to the neighbour they share the longest edge with (or vanish)
function despeckle(im, min) {
  const { w, h, px } = im;
  for (let round = 0; round < 40; round++) {
    const seen = new Uint8Array(w * h); let best = null;
    for (let i = 0; i < w * h; i++) {
      if (seen[i]) continue;
      const c = px[i], q = [i], touch = {}; seen[i] = 1;
      for (let k = 0; k < q.length; k++) {
        const x = q[k] % w, y = q[k] / w | 0;
        for (const [dx, dy] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
          const X = x + dx, Y = y + dy, j = Y * w + X;
          if (X < 0 || Y < 0 || X >= w || Y >= h) { touch[-1] = (touch[-1] || 0) + 1; continue; }
          if (px[j] === c) { if (!seen[j]) { seen[j] = 1; q.push(j); } } else touch[px[j]] = (touch[px[j]] || 0) + 1;
        }
      }
      if (q.length < min && (!best || q.length < best.q.length)) best = { q, to: +Object.entries(touch).sort((a, b) => b[1] - a[1])[0][0] };
    }
    if (!best) return im;
    for (const i of best.q) px[i] = best.to;
  }
  return im;
}
// The borders between regions, as polylines between junctions, smoothed and simplified
function borders(im, eps, keep = () => true) {
  const { w, h, px } = im, at = (x, y) => (x < 0 || y < 0 || x >= w || y >= h ? -1 : px[y * w + x]);
  const adj = new Map(), key = (x, y) => y * 64 + x;
  const add = (a, b) => { (adj.get(a) || adj.set(a, new Set()).get(a)).add(b); (adj.get(b) || adj.set(b, new Set()).get(b)).add(a); };
  for (let y = 0; y <= h; y++) for (let x = 0; x <= w; x++) {
    const p = at(x, y), u = at(x, y - 1), l = at(x - 1, y);
    if (p !== u && keep(p, u)) add(key(x, y), key(x + 1, y));
    if (p !== l && keep(p, l)) add(key(x, y), key(x, y + 1));
  }
  const used = new Set(), ek = (a, b) => (a < b ? a + ':' + b : b + ':' + a), lines = [], xy = k => [k % 64, k / 64 | 0];
  const walk = (a, b) => {
    const l = [a]; let p = a, q = b;
    for (;;) {
      used.add(ek(p, q)); l.push(q);
      const n = adj.get(q);
      if (n.size !== 2 || q === a) break;
      const r = [...n].find(k => k !== p); if (used.has(ek(q, r))) break;
      p = q; q = r;
    }
    return l.map(xy);
  };
  for (const [a, n] of adj) if (n.size !== 2) for (const b of n) if (!used.has(ek(a, b))) lines.push(walk(a, b));
  for (const [a, n] of adj) for (const b of n) if (!used.has(ek(a, b))) lines.push(walk(a, b));
  return lines.map(l => simplify(l, eps));
}
function rdp(p, eps) {
  if (p.length < 3) return p;
  const [a, b] = [p[0], p[p.length - 1]], L = Math.hypot(b[0] - a[0], b[1] - a[1]);
  let m = 0, mi = 0;
  for (let i = 1; i < p.length - 1; i++) {
    const d = L ? Math.abs((b[0] - a[0]) * (a[1] - p[i][1]) - (a[0] - p[i][0]) * (b[1] - a[1])) / L : Math.hypot(p[i][0] - a[0], p[i][1] - a[1]);
    if (d > m) { m = d; mi = i; }
  }
  return m <= eps ? [a, b] : [...rdp(p.slice(0, mi + 1), eps).slice(0, -1), ...rdp(p.slice(mi), eps)];
}
function simplify(l, eps) {
  const closed = l[0][0] === l[l.length - 1][0] && l[0][1] === l[l.length - 1][1];
  // the middles of the pixel edges: a staircase becomes a slope
  let m = []; for (let i = 1; i < l.length; i++) m.push([(l[i - 1][0] + l[i][0]) / 2, (l[i - 1][1] + l[i][1]) / 2]);
  if (!closed) return rdp([l[0], ...m, l[l.length - 1]], eps);
  let far = 0, fd = -1; m.forEach((p, i) => { const d = Math.hypot(p[0] - m[0][0], p[1] - m[0][1]); if (d > fd) { fd = d; far = i; } });
  return [...rdp(m.slice(0, far + 1), eps).slice(0, -1), ...rdp([...m.slice(far), m[0]], eps)];
}
const toLines = ps => ps.flatMap(p => p.slice(1).map((b, i) => ({ t: 'l', x1: p[i][0], y1: p[i][1], x2: b[0], y2: b[1] })));

// Giana: three sprites, a pixel lower each. At 25 pixels a faithful trace is a blob, so she is drawn
// as a cartoon whose parts follow the sprite: the head, the skirt (blue), the shoes (white) and a
// stretched arm are measured in the pose; what faces left is drawn mirrored
const library = new Map();
function giana(ptrs) {
  const k = 'g' + ptrs;
  if (library.has(k)) return library.get(k);
  const { px } = composite([{ ptr: ptrs[0], mc: 1, col: 7 }, { ptr: ptrs[1], mc: 1, col: 6, dy: 1 }, { ptr: ptrs[2], mc: 0, col: 1, dy: 2 }]);
  const find = (c, ya, yb, xa = 0, xb = 24) => {   // the box and the centre of a colour
    let n = 0, b = { x0: 99, x1: -1, y0: 99, y1: -1, x: 0 };
    for (let y = ya; y < yb; y++) for (let x = xa; x < xb; x++) if (c.includes(px[y * 24 + x])) { n++; b.x += x + .5; b.x0 = Math.min(b.x0, x); b.x1 = Math.max(b.x1, x + 1); b.y0 = Math.min(b.y0, y); b.y1 = Math.max(b.y1, y + 1); }
    b.x /= n || 1; return n ? b : null;
  };
  const hair = find([7], 3, 8), eye = find([1], 5, 13), skirt = find([6], 13, 21), c = (hair.x0 + hair.x1) / 2, front = eye.x1 - eye.x0 > 6;
  const left = !front && eye.x < c, m = left ? -1 : 1;   // m: forward
  const s = [], L = (x1, y1, x2, y2) => s.push({ t: 'l', x1, y1, x2, y2 }), P = (...p) => { for (let i = 2; i < p.length; i += 2) L(p[i - 2], p[i - 1], p[i], p[i + 1]); };
  const E = (cx, cy, rx, ry, mask) => s.push({ t: 'e', cx, cy, rx, ry, mask });
  E(c, 8.6, 7.4, 5.2);                                                    // the head
  const b = front ? c : c - 1.5 * m;                                      // the bow: two loops and a knot
  P(b - 1, 2.6, b - 5.5, .3, b - 5.5, 4.4, b - 1, 2.6); P(b + 1, 2.6, b + 5.5, .3, b + 5.5, 4.4, b + 1, 2.6); P(b - 1, 2.6, b + 1, 2.6);
  for (const d of front ? [-1, 1] : [-m]) P(c + 7.3 * d, 8, c + 8.8 * d, 14, c + 4.6 * d, 12.8);   // her hair, down to the shoulders
  if (front) { E(c - 3, 9, 1.2, 1.8); E(c + 3, 9, 1.2, 1.8); P(c - 7, 7.4, c, 5.8, c + 7, 7.4); }
  else { P(c - 2.5 * m, 13.4, c + .5 * m, 8, c + 7 * m, 6.6); E(c + 4 * m, 9.4, .9, 1.5); }   // the fringe, the eye
  const k0 = skirt.x0, k1 = skirt.x1, ky = skirt.y0, mid = (k0 + k1) / 2;
  const hem = ky + 1.4;
  P(mid - 2.6, 13.8, k0, hem, k1, hem, mid + 2.6, 13.8);                 // the dress, a little short: room for the legs
  // an arm: the skin that reaches furthest beside the body, if it does
  for (const d of front ? [-1, 1] : [m]) {
    let best = null;
    for (let y = 8; y < 18; y++) for (let x = 0; x < 24; x++) if (px[y * 24 + x] === 10 && (x + .5 - c) * d > 8 && (!best || (x - best[0]) * d > 0)) best = [x, y];
    if (best) L(mid + 2.2 * d, 14.6, best[0] + .5, best[1] + .5);
  }
  // the shoes: the white pieces at the bottom, each a stroke with the piece's tilt (the heel up behind,
  // the toes up in front), and a leg to each. In mid-step one is in the air above the other. Their
  // height over the ground counts 1.2 times: at 25 pixels a lifted foot would hardly show
  const white = (x, y) => x >= 0 && x < 24 && y >= 17 && y < 24 && px[y * 24 + x] === 1, seen = new Set(), feet = [], GROUND = 22.4, LIFT = 1.2;
  for (let y = 17; y < 24; y++) for (let x = 0; x < 24; x++) if (white(x, y) && !seen.has(y * 24 + x)) {
    const q = [[x, y]]; seen.add(y * 24 + x);
    for (let i = 0; i < q.length; i++) for (let v = -1; v < 2; v++) for (let u = -1; u < 2; u++) { const X = q[i][0] + u, Y = q[i][1] + v; if (white(X, Y) && !seen.has(Y * 24 + X)) { seen.add(Y * 24 + X); q.push([X, Y]); } }
    if (q.length < 2) continue;
    const n = q.length, mx = q.reduce((t, p) => t + p[0], 0) / n, my = q.reduce((t, p) => t + p[1], 0) / n;
    const vx = q.reduce((t, p) => t + (p[0] - mx) ** 2, 0), xy = q.reduce((t, p) => t + (p[0] - mx) * (p[1] - my), 0), t = Math.max(-.6, Math.min(.6, xy / vx));
    let a = Math.min(...q.map(p => p[0])) + .3, b = Math.max(...q.map(p => p[0])) + .7; const low = Math.max(...q.map(p => p[1])) + .4;
    const tilt = low > 22 && Math.abs(t) < .3 ? 0 : t;                    // a shoe that stands is flat
    if (low < 22 && b - a < 3.6) { a = mx + .5 - 1.8; b = a + 3.6; }      // one in the air, half hidden by the leg
    const top = low - Math.abs(tilt) * (b - a), up = y => GROUND - (GROUND - y) * LIFT;   // its lowest end on the piece's lowest row
    feet.push({ x: mx + .5, a, b, ya: up(tilt > 0 ? top : low), yb: up(tilt > 0 ? low : top) });
  }
  feet.sort((p, q) => p.x - q.x).forEach((f, i) => {
    const hip = mid + (feet.length > 1 && feet[1].x - feet[0].x > 3 ? (i ? 2 : -2) : 0), heel = (front ? i === 0 : m < 0) ? [f.b, f.yb, f.a, f.ya] : [f.a, f.ya, f.b, f.yb];
    P(hip, hem, ...heel);
  });
  library.set(k, s); return s;
}
// The owls (two poses): drawn by hand too
function owl() {
  const s = [], L = (...p) => { for (let i = 2; i < p.length; i += 2) s.push({ t: 'l', x1: p[i - 2], y1: p[i - 1], x2: p[i], y2: p[i + 1] }); };
  s.push({ t: 'e', cx: 12, cy: 12, rx: 10, ry: 7.5, mask: 0xF9 });   // open at the top, between the horns
  L(3.2, 8.2, .5, 1, 8, 5, 16, 5, 23.5, 1, 20.8, 8.2);
  L(5, 8.6, 12, 12, 19, 8.6);
  s.push({ t: 'e', cx: 7.8, cy: 12.4, rx: 1.5, ry: 1.5 }, { t: 'e', cx: 16.2, cy: 12.4, rx: 1.5, ry: 1.5 });
  L(8, 16, 12, 15, 16, 16);
  return s;
}
function sprite(q) {
  const k = 's' + q.ptr;
  if (q.ptr === 0x92 || q.ptr === 0x93) return owl();
  if (!library.has(k)) library.set(k, toLines(borders(despeckle(composite([{ ptr: q.ptr, mc: q.mc, col: q.col }]), 8), 0.9)));
  return library.get(k);
}

// ---------------------------------------------------------------- the playfield
// Screen codes (stage 1). Coordinates: pixels of the 320 x 200 screen, y down.
const GROUND = c => c >= 0x3A && c <= 0x42 || c >= 0x79 && c <= 0x7E;
const PIPE = c => c >= 0x5D && c <= 0x6B, BUSH = c => c >= 0xAA && c <= 0xB3 || c >= 0xBE && c <= 0xCF, CLOUD = c => c >= 0xDA && c <= 0xE3;
const BRIDGE = c => c === 0x52 || c === 0x53;
const MUSH = c => c >= 0xB4 && c <= 0xBD, DIAMOND = c => c >= 0xA6 && c <= 0xA9;
function playfield(st) {
  const s = [], g = (x, y) => (x < 0 || x >= 40 || y < 2 || y >= 25 ? 0 : st.screen[y * 40 + x]);
  const L = (x1, y1, x2, y2, b) => s.push({ t: 'l', x1: x1 + st.xs, y1, x2: x2 + st.xs, y2, b });
  const E = (cx, cy, rx, ry, mask) => s.push({ t: 'e', cx: cx + st.xs, cy, rx, ry, mask });
  // Ground: its surface as one stroke from gap to gap, the edges of a gap down to the bottom
  for (let y = 2; y < 25; y++) for (let x = 0; x < 40; x++) if (GROUND(g(x, y)) && !GROUND(g(x, y - 1)) && (!GROUND(g(x - 1, y)) || GROUND(g(x - 1, y - 1)))) {
    let e = x; while (GROUND(g(e + 1, y)) && !GROUND(g(e + 1, y - 1))) e++;
    L(x * 8, y * 8, e * 8 + 8, y * 8, 1);
    const base = y * 8, bot = 200;
    if (x > 0 && !g(x - 1, y)) { L(x * 8, base, x * 8 + 2, base + 8); L(x * 8 + 2, base + 8, x * 8 + 5, bot); }
    if (e < 39 && !g(e + 1, y)) { L(e * 8 + 8, base, e * 8 + 6, base + 8); L(e * 8 + 6, base + 8, e * 8 + 3, bot); }
    x = e;
  }
  // Blocks, two characters high: brick, gold and used ones three wide, the stairs' two. A row of them
  // is two long strokes and the walls between; where blocks stand on blocks, one stroke
  const block = (x, y) => {
    const c = g(x, y), d = g(x + 1, y);
    return c === 0x43 && (d === 0xEB || x === 39) ? ['brick', 3] : c === 0x46 && g(x, y + 1) === 0x49 ? ['gold', 3] : c === 0x4C && d === 0x4D ? ['used', 3] : c === 0x4C && (d === 0x4E || x === 39) ? ['stair', 2] : null;
  };
  for (let y = 2; y < 24; y++) for (let x = 0; x < 40; x++) {
    let k = block(x, y); if (!k) continue;
    let e = x, from = null; L(x * 8, y * 8, x * 8, y * 8 + 16);
    const under = to => { if (from !== null) L(from * 8, y * 8 + 16, to * 8, y * 8 + 16); from = null; };
    for (; (k = block(e, y)); e += k[1]) {
      if (block(e, y + 2) || GROUND(g(e, y + 2))) under(e); else if (from === null) from = e;
      if (e + k[1] < 40) L((e + k[1]) * 8, y * 8, (e + k[1]) * 8, y * 8 + 16);
      if (k[0] === 'gold') E(e * 8 + 12, y * 8 + 8, 6, 3.2);
    }
    under(e); L(x * 8, y * 8, e * 8, y * 8);
    x = e - 1;
  }
  // A bridge: its deck, and the rope under it
  for (let y = 2; y < 25; y++) for (let x = 0; x < 40; x++) if (BRIDGE(g(x, y))) {
    let e = x; while (BRIDGE(g(e + 1, y))) e++;
    L(x * 8, y * 8, e * 8 + 8, y * 8); L(x * 8, y * 8 + 5, e * 8 + 8, y * 8 + 5); x = e;
  }
  for (let y = 2; y < 25; y++) for (let x = 0; x < 40; x++) {
    const c = g(x, y), X = x * 8, Y = y * 8;
    if (c === 0xA6) { const a = X + 8, b = Y + 8; L(a, b - 8, a + 8, b); L(a + 8, b, a, b + 8); L(a, b + 8, a - 8, b); L(a - 8, b, a, b - 8); L(a, b - 8, a, b + 8); L(a - 8, b, a + 8, b); }
    if (c === 0xF7 || c >= 0xF3 && c <= 0xF9 && c !== 0xF7 && y > 2) { const a = X + 4, b = Y + 4; L(a, b - 4, a + 4, b); L(a + 4, b, a, b + 4); L(a, b + 4, a - 4, b); L(a - 4, b, a, b - 4); }
    if (c === 0xB4) { E(X + 16, Y + 8, 16, 7.5, 0x0F); L(X, Y + 8, X + 32, Y + 8); L(X + 11, Y + 8, X + 12, Y + 24); L(X + 21, Y + 8, X + 20, Y + 24); }
  }
  // Pipes: 6 characters wide, the outline and a ring under the rim
  for (let x = 0; x < 40; x++) {
    let top = -1; for (let y = 2; y < 25; y++) if (g(x, y) === 0x5D) { top = y; break; }
    if (top < 0) continue;
    let bot = top; while (PIPE(g(x, bot))) bot++;
    const X = x * 8, W = 46;
    L(X, top * 8, X + W, top * 8, 1); L(X, top * 8, X, top * 8 + 8); L(X + W, top * 8, X + W, top * 8 + 8); L(X, top * 8 + 8, X + W, top * 8 + 8, 1);
    L(X + 4, top * 8 + 8, X + 4, bot * 8); L(X + W - 4, top * 8 + 8, X + W - 4, bot * 8);
  }
  return s;
}
function unknown(st) {   // codes no rule draws, to see what a stage still needs
  const m = {}; for (let i = 80; i < 1000; i++) { const c = st.screen[i]; if (c && !GROUND(c) && !PIPE(c) && !BUSH(c) && !CLOUD(c) && !MUSH(c) && !DIAMOND(c) && !(c >= 0x43 && c <= 0x53) && ![0xEB, 0xF2, 0xF7].includes(c)) m[c.toString(16)] = (m[c.toString(16)] || 0) + 1; }
  return m;
}
function scene(st) {
  const move = (s, dx, dy) => s.map(o => (o.t === 'l' ? { ...o, x1: o.x1 + dx, x2: o.x2 + dx, y1: o.y1 + dy, y2: o.y2 + dy } : { ...o, cx: o.cx + dx, cy: o.cy + dy }));
  const g = st.sprites.filter(q => q.n < 3), hero = g[0].y > 226 ? [] : move(giana(g.map(q => q.ptr)), g[0].x - 24, g[0].y - 50);   // (below the screen: she fell)
  const others = st.sprites.filter(q => q.n > 2 && q.ptr !== 0xC0 && q.ptr >= 0x5D).map(q => move(sprite(q), q.x - 24, q.y - 50));
  return { hero, others, field: playfield(st), gx: g[0].x - 24 + 12 };
}

// ---------------------------------------------------------------- to orbits, by the firmware's picture code
const ctx = {}; vm.createContext(ctx);
vm.runInContext(fs.readFileSync(path.join(ROOT, 'simulator', 'js', 'scope-wasm.js'), 'utf8').replace(/^const /m, 'var '), ctx);
const W = new WebAssembly.Instance(new WebAssembly.Module(Buffer.from(ctx.SCOPE_WASM, 'base64')), {}).exports;
// The output's gain: the DG7-74A's (the controller's default). A centre lies within +-1 of the outputs, so at
// gain 1 (DG7-32, a scope) nothing can be centred beyond +-1: there the picture has to be smaller (--scope)
const SCOPE = process.argv.includes('--scope');
const GX = SCOPE ? .74 : W.tube_gain(1, 0), GY = SCOPE ? .74 : W.tube_gain(1, 1);
const K = 0.0135;   // picture units per C64 pixel: the ground's surface at -0.8
const TUBE = 1.3, SETTLE = 4, SLEW = 450;
// parts: [[shapes, bright]...]; f: {k, cx, cy} pixels to picture units
function orbits(parts, f, round = TUBE) {
  W.dl_begin(0, 0, 1); W.dl_round(round); W.dl_gain(GX, GY);
  const X = x => (x - f.cx) * f.k, Y = y => (f.cy - y) * f.k, counts = [];
  const read = () => {
    const n = W.dl_count(), sz = W.dl_item_size(), v = new DataView(W.memory.buffer, W.dl_items(), n * sz), it = [];
    for (let i = 0; i < n; i++) { const o = i * sz; it.push({ mux: v.getUint8(o + 8), mask: v.getUint8(o + 9), rep: v.getUint8(o + 10), len: v.getFloat32(o + 12, true), ax: v.getUint16(o, true) / 65535 * .96 / GX, ay: v.getUint16(o + 2, true) / 65535 * .96 / GY, px: v.getUint16(o + 4, true), py: v.getUint16(o + 6, true) }); }
    return it;
  };
  const bright = [];
  for (const [shapes, br] of parts) {
    const before = read().length;
    for (const s of shapes) {
      if (s.t === 'e' && round && [...Array(16).keys()].some(j => (s.mask || 255) >> (j >> 1) & 1 && Math.hypot(X(s.cx - s.rx * Math.cos(j * Math.PI / 8)), Y(s.cy - s.ry * Math.sin(j * Math.PI / 8))) > round)) {   // over the edge: whole octants would go, so as strokes
        for (let i = 0; i < 16; i++) if ((s.mask || 255) >> (i >> 1) & 1) { const q = j => [X(s.cx - s.rx * Math.cos(j * Math.PI / 8)), Y(s.cy - s.ry * Math.sin(j * Math.PI / 8))]; W.dl_line(...q(i), ...q(i + 1)); }
        continue;
      }
      if (s.t === 'e') { W.dl_ellipse(X(s.cx), Y(s.cy), s.rx * f.k, s.ry * f.k, s.mask || 255); continue; }
      // the DAC's largest size is 0.96 and a centre lies within +-1: longer strokes in pieces, cut to the round edge first
      const L = Math.hypot(s.x2 - s.x1, s.y2 - s.y1) * f.k, n = Math.max(1, Math.ceil(L / 2.6));
      for (let i = 0; i < n; i++) { const a = i / n, b = (i + 1) / n, q = t => [X(s.x1 + (s.x2 - s.x1) * t), Y(s.y1 + (s.y2 - s.y1) * t)]; W.dl_line(...q(a), ...q(b)); }
    }
    while (bright.length < W.dl_count()) bright.push(br || 1);
    counts.push([before, W.dl_count()]);
  }
  const items = read(); items.forEach((i, n) => { i.rep = Math.max(1, Math.min(16, Math.round(i.len / .45 * bright[n]))); });   // scope_dl.bright
  counts.forEach((c, n) => { counts[n] = items.slice(...c).reduce((s, i) => s + i.rep, 0); });
  let dark = 0, last = items[items.length - 1];
  for (const i of items) { if (last && Math.max(Math.abs(i.px - last.px), Math.abs(i.py - last.py)) > (SETTLE + 1) * SLEW) dark++; last = i; }   // stream.c, long_jump
  return { items, counts, dark, lit: items.reduce((s, i) => s + i.rep, 0) };
}
// The phosphor: every orbit leaves the same light, spread over its path in time (bright where the beam is slow)
function phosphor(r, N, tube = true, half = 1.36) {
  const A = new Float32Array(N * N), S = N / 2 / half, sig = 0.0065 * S, R = Math.ceil(3 * sig);
  for (const it of r.items) {
    const cx = (it.px / 4095 * 2 - 1) / GX, cy = (it.py / 4095 * 2 - 1) / GY, steps = Math.max(64, Math.ceil(Math.max(it.ax, it.ay) * S * 4) & ~7);
    for (let j = 0; j < steps; j++) {
      if (!(it.mask >> (j * 8 / steps | 0) & 1)) continue;
      const p = (j + .5) / steps * 2 * Math.PI, x = -Math.cos(p) * it.ax, y = it.mux === 0 ? Math.sin(p) * it.ay : it.mux === 1 ? -Math.cos(p) * it.ay : it.mux === 2 ? Math.cos(p) * it.ay : 0;
      const u = N / 2 + (cx + x) * S, v = N / 2 - (cy + y) * S, e = it.rep / steps;
      for (let b = Math.max(0, Math.floor(v) - R); b <= Math.min(N - 1, v + R); b++) for (let a = Math.max(0, Math.floor(u) - R); a <= Math.min(N - 1, u + R); a++)
        A[b * N + a] += e * Math.exp(-((a + .5 - u) ** 2 + (b + .5 - v) ** 2) / (2 * sig * sig));
    }
  }
  const out = Buffer.alloc(N * N * 3);
  const ref = 0.09;   // a stroke at the list's usual brightness comes out at a third, at 3 times it at two thirds
  for (let i = 0; i < N * N; i++) {
    const x = (i % N + .5 - N / 2) / S, y = (N / 2 - (i / N | 0) - .5) / S, rr = Math.hypot(x, y), l = 1 - Math.exp(-A[i] / ref);
    const bg = tube ? (rr > 1.3 && rr < 1.325 ? 60 : rr > 1.3 ? 18 : 6) : 6;
    out[3 * i] = Math.min(255, bg + 150 * l * l); out[3 * i + 1] = Math.min(255, bg + 250 * l); out[3 * i + 2] = Math.min(255, bg + 165 * l * l);
  }
  return out;
}
const png = (rgb, w, h, f) => execFileSync('ffmpeg', ['-loglevel', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', `${w}x${h}`, '-i', '-', f], { input: rgb });

const cmd = process.argv[2];
if (cmd === 'poses') {
  const cells = [];
  for (let p = 0x30; p <= 0x5A; p += 3) cells.push([p.toString(16), giana([p, p + 1, p + 2])]);
  for (const p of [0x92, 0x93, 0x94, 0x95, 0x85, 0x86, 0x70, 0x71, 0x74]) cells.push([p.toString(16), sprite({ ptr: p, mc: 1, col: 1 })]);
  const N = 300, C = 6, Rr = Math.ceil(cells.length / C), out = Buffer.alloc(C * N * Rr * N * 3); let t = [];
  cells.forEach(([n, s], i) => {
    const r = orbits([[s]], { k: 0.07, cx: 12, cy: 12 }, 0), a = phosphor(orbits([[s]], { k: .07, cx: 12, cy: 12 }, 0), N, false, 1);
    const small = orbits([[s]], { k: K, cx: 12, cy: 12 }, 0); t.push(`${n}: ${small.lit}`);
    for (let y = 0; y < N; y++) a.copy(out, ((i / C | 0) * N + y) * C * N * 3 + (i % C) * N * 3, y * N * 3, (y + 1) * N * 3);
  });
  png(out, C * N, Rr * N, path.join(DIR, 'poses.png')); console.log('orbits at game size:', t.join(', '));
} else if (cmd === 'stills') {
  for (const name of process.argv.slice(3).filter(a => a[0] !== '-').length ? process.argv.slice(3).filter(a => a[0] !== '-') : ['gap', 'jump', 'hit', 'owl']) {
    const st = cap.stills[name], c = scene(st), f = { k: K, cx: c.gx + 22, cy: 176 - .8 / K };
    const r = orbits([[c.hero, 3], [c.others.flat(), 3], [c.field, 3]], f), tot = r.lit + r.dark;
    png(phosphor(r, 900), 900, 900, path.join(DIR, `still-${name}.png`));
    console.log(`${name}: ${tot} orbits (Giana ${r.counts[0]}, enemies ${r.counts[1]}, playfield ${r.counts[2]}, blank moves ${r.dark}), ${r.items.length} shapes, ${tot <= 625 ? '50 Hz with ' + (625 - tot) + ' to spare' : (31250 / tot).toFixed(1) + ' Hz'}; not drawn: ${JSON.stringify(unknown(st))}`);
  }
}
else if (cmd === 'film') {   // the recorded run beside the original: film.mp4
  const film = JSON.parse(fs.readFileSync(path.join(DIR, 'film.json'))), raw = fs.readFileSync(path.join(DIR, 'film.raw')), N = 600, w = 900;
  const PAL = [[0, 0, 0], [255, 255, 255], [150, 40, 40], [90, 210, 200], [160, 60, 165], [75, 170, 70], [50, 45, 160], [215, 220, 105], [160, 95, 40], [105, 70, 0], [200, 110, 105], [95, 95, 95], [140, 140, 140], [155, 230, 150], [120, 115, 220], [180, 180, 180]];
  const ff = require('child_process').spawn('ffmpeg', ['-loglevel', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', `${w + N}x${N}`, '-r', '50', '-i', '-', '-pix_fmt', 'yuv420p', '-crf', '20', path.join(DIR, 'film.mp4')], { stdio: ['pipe', 'inherit', 'inherit'] });
  (async () => {
    const tot = [], un = {};
    for (let i = 0; i < film.length; i++) {
      const c = scene(film[i]), r = orbits([[c.hero, 3], [c.others.flat(), 3], [c.field, 3]], { k: K, cx: c.gx + 22, cy: 176 - .8 / K }), a = phosphor(r, N), out = Buffer.alloc((w + N) * N * 3, 16);
      tot.push(r.lit + r.dark); Object.assign(un, unknown(film[i]));
      const S = w / 320;
      for (let y = 0; y < N; y++) {
        const sy = Math.floor((y - (N - 200 * S) / 2) / S);
        if (sy >= 0 && sy < 200) for (let x = 0; x < w; x++) { const p = PAL[raw[i * 64000 + sy * 320 + (x / S | 0)] & 15], o = (y * (w + N) + x) * 3; out[o] = p[0]; out[o + 1] = p[1]; out[o + 2] = p[2]; }
        a.copy(out, (y * (w + N) + w) * 3, y * N * 3, (y + 1) * N * 3);
      }
      if (!ff.stdin.write(out)) await new Promise(k => ff.stdin.once('drain', k));
    }
    ff.stdin.end(); const q = [...tot].sort((a, b) => a - b);
    console.log(`film: ${film.length} frames; orbits median ${q[q.length >> 1]}, most ${q[q.length - 1]} (frame ${tot.indexOf(q[q.length - 1])}); codes without a rule: ${Object.keys(un).join(' ') || 'none'}`);
  })();
}
