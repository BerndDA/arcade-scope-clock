// Hardware model and the display list (the firmware's, as WebAssembly)
'use strict';

// ============================================================================
// Hardware model (scope-clock-design.md)
//   One orbit = 8 PIO states at 31.25 kHz = 32 µs. X always gets the sine,
//   the DG409 gives Y cos (circle/ellipse), sin (rising line), −sin (falling
//   line) or 0 V. A DAC8812 (16 bit) scales X and Y, an MCP4922 (12 bit)
//   sets the centre. An 8-bit octant mask blanks eighths of the orbit.
//   Coordinates here: ±1 = ±2.5 V at the X/Y outputs.
// ============================================================================
const ORBIT_HZ = 31250, ORBIT_S = 1 / ORBIT_HZ;
const FRAME_S = 1 / 50, ORBITS_PER_FRAME = Math.round(FRAME_S * ORBIT_HZ);   // 625
const MUX_COS = 0, MUX_SIN = 1, MUX_NSIN = 2, MUX_ZERO = 3;
// The cosine square wave's phase (scope.h): the mux byte's bits 2-7 in 1/64 orbit, py's top 4 bits
// sixteenths of that; 0 as usual. The controller dithers between the two steps (cosFilter).
const PHASE_STEPS = 64, PHASE_SUB = 16, FILTER_Q = 20;
const orbitPhase = (m, py) => (m >> 2) * PHASE_SUB | py >> 12;
// px's bit 12: an orbit of a spiral (scope.h SCOPE_POS_SPIRAL), its sizes running on to the next orbit's
const POS_SPIRAL = 0x1000;
const SIZE_FULL = 0.96;          // ±6 V filter output × 0.4 summer gain / 2.5 V
const TAU = Math.PI * 2, HALF_PI = Math.PI / 2, OCT = Math.PI / 4;
const clamp = (v, a, b) => v < a ? a : v > b ? b : v;

const sizeVal = c => c / 65535 * SIZE_FULL;
const posVal = c => c / 4095 * 2 - 1;

// Octant convention: octant 0 starts at the circle's leftmost point and the
// beam runs clockwise over the top, so 0x0F is the top half (as in the doc).
// In orbit phase φ the beam sits at (−cos φ, sin φ) = (sin θ, cos θ), θ = φ − 90°.

// ---------------------------------------------------------------------------
// Display list and font: the firmware's own code (firmware/common/scope), as
// WebAssembly from js/scope-wasm.js. scopeReady resolves once it is loaded.
// ---------------------------------------------------------------------------
let SW = null;   // its exports
const scopeReady = (() => {
  const bin = atob(SCOPE_WASM), bytes = new Uint8Array(bin.length);
  for (let i = 0; i < bin.length; i++) bytes[i] = bin.charCodeAt(i);
  return WebAssembly.instantiate(bytes, {}).then(r => { SW = r.instance.exports; SW.srand_scope((Date.now() >>> 0) || 1); });
})();
const utf8 = new TextEncoder();
function scopeText(str) {   // into text_buf() as UTF-8, zero-terminated
  const b = utf8.encode(String(str)), max = SW.text_max() - 1;
  let n = Math.min(b.length, max);
  while (n < b.length && n > 0 && (b[n] & 0xC0) === 0x80) n--;   // don't cut a character
  const mem = new Uint8Array(SW.memory.buffer, SW.text_buf(), n + 1);
  mem.set(b.subarray(0, n)); mem[n] = 0;
}
function wasmString(ptr) {   // a zero-terminated C string
  const m = new Uint8Array(SW.memory.buffer);
  let e = ptr; while (m[e]) e++;
  return new TextDecoder().decode(m.subarray(ptr, e));
}
const cpOf = ch => ch.codePointAt(0);
const fontHas = ch => !!SW.font_has(cpOf(ch));
const fontWidth = ch => SW.font_width(cpOf(ch));
const fontChars = () => Array.from({ length: SW.font_count() }, (_, i) => String.fromCodePoint(SW.font_cp(i)));

// What core 0 would send per shape (DAC codes, mux, mask, repeats). Each call runs the C code
// on its scratch list and copies the new orbits into items, so several lists can be built at once.
class DisplayList {
  constructor(ox = 0, oy = 0) { this.items = []; this.ox = ox; this.oy = oy; }
  // W: the module f draws with, if it isn't the picture code's (giana.js)
  run(f, bright = 1, W = SW) {
    W.dl_begin(this.ox, this.oy, bright);
    const T = typeof S !== 'undefined' && typeof TUBES !== 'undefined' ? TUBES[S.display] : null;
    W.dl_round(T ? SW.tube_r() : 0);   // a tube cuts the picture round
    W.dl_gain(T ? SW.tube_gain(T.gain, 0) : 1, T ? SW.tube_gain(T.gain, 1) : 1);   // and sizes it for its screen
    f();
    const n = W.dl_count(), size = W.dl_item_size(), v = new DataView(W.memory.buffer, W.dl_items(), n * size);
    for (let i = 0; i < n; i++) {
      const o = i * size, sx = v.getUint16(o, true), sy = v.getUint16(o + 2, true), px0 = v.getUint16(o + 4, true), py0 = v.getUint16(o + 6, true);
      const m = v.getUint8(o + 8), px = px0 & 0xFFF, py = py0 & 0xFFF;
      this.items.push({ mux: m & 3, phase: orbitPhase(m, py0), spiral: !!(px0 & POS_SPIRAL), sx, sy, px, py, mask: v.getUint8(o + 9), orbits: v.getUint8(o + 10),
        pathLen: v.getFloat32(o + 12, true), ax: sizeVal(sx), ay: sizeVal(sy), cx: posVal(px), cy: posVal(py) });
    }
  }
  ellipse(cx, cy, rx, ry, mask = 0xFF, bright = 1) { this.run(() => SW.dl_ellipse(cx, cy, rx, ry, mask & 255), bright); }
  circle(cx, cy, r, mask = 0xFF, bright = 1) { this.ellipse(cx, cy, r, r, mask, bright); }
  line(x1, y1, x2, y2, bright = 1) { this.run(() => SW.dl_line(x1, y1, x2, y2), bright); }
  text(str, x, y, h, bright = 1) { scopeText(str); this.run(() => SW.dl_text(x, y, h), bright); }
  // One glyph, its cell's origin at x0, y0, s = half the cap height
  glyph(ch, x0, y0, s) { this.run(() => SW.dl_glyph(cpOf(ch), x0, y0, s)); }
  // A scene drawn in C: scene('test'), scene('digital', ...)
  scene(name, ...args) { this.run(() => SW['scene_' + name](...args)); }
}
