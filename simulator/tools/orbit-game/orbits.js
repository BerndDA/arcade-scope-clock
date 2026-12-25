// Shapes to orbits by the firmware's own picture code (the WebAssembly), and the orbits to a picture of the
// tube's phosphor: shared by shapes.js (Giana) and ../gta-city/still.js. --scope on the command line: for a
// scope's +-1 (gain 0.74) instead of the DG7-74A.
const fs = require('fs'), path = require('path'), vm = require('vm'), { execFileSync } = require('child_process');
const ROOT = path.join(__dirname, '..', '..', '..');
const ctx = {}; vm.createContext(ctx);
vm.runInContext(fs.readFileSync(path.join(ROOT, 'simulator', 'js', 'scope-wasm.js'), 'utf8').replace(/^const /m, 'var '), ctx);
const W = new WebAssembly.Instance(new WebAssembly.Module(Buffer.from(ctx.SCOPE_WASM, 'base64')), {}).exports;
// The output's gain: the DG7-74A's (the controller's default). A centre lies within +-1 of the outputs, so at
// gain 1 (DG7-32, a scope) nothing can be centred beyond +-1: there the picture has to be smaller (--scope)
const SCOPE = process.argv.includes('--scope');
const GX = SCOPE ? .74 : W.tube_gain(1, 0), GY = SCOPE ? .74 : W.tube_gain(1, 1);
const TUBE = 1.3, SETTLE = 4, SLEW = 450, BRIGHT = 3;
function orbits(shapes, round = TUBE, bright = BRIGHT, short = false) {   // counts: Giana, enemies, playfield, background (dim); bright: the packet's beam time per length, /16 (VICE: 48); short: the background's short lines lit for a part of their orbit, as VIDEO does (scope_dl_window_short)
  W.dl_begin(0, 0, 1); W.dl_round(round); W.dl_gain(GX, GY);
  const part = [], light = [], counts = [0, 0, 0, 0];
  const read = () => {
    const n = W.dl_count(), sz = W.dl_item_size(), v = new DataView(W.memory.buffer, W.dl_items(), n * sz), it = [];
    for (let i = 0; i < n; i++) { const o = i * sz; it.push({ mux: v.getUint8(o + 8), mask: v.getUint8(o + 9), rep: v.getUint8(o + 10), len: v.getFloat32(o + 12, true), ax: v.getUint16(o, true) / 65535 * .96 / GX, ay: v.getUint16(o + 2, true) / 65535 * .96 / GY, px: v.getUint16(o + 4, true), py: v.getUint16(o + 6, true) }); }
    return it;
  };
  for (const s of shapes) {
    if (s.t === 'e') W.dl_ellipse(...s.v, s.mask); else W.dl_line(...s.v);
    while (part.length < W.dl_count()) { part.push(s.part); light.push(s.light ?? 1); }
  }
  const items = read(); items.forEach((i, n) => { i.rep = Math.max(1, Math.min(16, Math.round(i.len / .45 * (part[n] !== 3 ? bright * light[n] : i.mux ? 1 : 2)))); counts[part[n]] += i.rep; });   // scope_dl.bright
  if (short) items.forEach((i, n) => {
    if (part[n] !== 3 || !i.mux || i.len >= .45) return;
    i.win = Math.max(1, Math.min(16, Math.round(16 * i.len / .45)));
    const k = 1 / Math.sin(i.win * Math.PI / 32);
    i.ax *= k; i.ay *= k;
  });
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
      if (it.win ? Math.abs((j + .5) * 64 / steps - 48) > it.win : !(it.mask >> (j * 8 / steps | 0) & 1)) continue;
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
module.exports = { orbits, phosphor, png, W, GX, GY, TUBE };
