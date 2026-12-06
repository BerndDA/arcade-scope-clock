// Hardware model, vector font and display list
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
const SIZE_FULL = 0.96;          // ±6 V filter output × 0.4 summer gain / 2.5 V
const LREF = 0.45;               // path length per orbit that sets the brightness target
const TAU = Math.PI * 2, HALF_PI = Math.PI / 2, OCT = Math.PI / 4;
const clamp = (v, a, b) => v < a ? a : v > b ? b : v;

const sizeCode = a => clamp(Math.round(a / SIZE_FULL * 65535), 0, 65535);
const posCode = v => clamp(Math.round((v + 1) / 2 * 4095), 0, 4095);
const sizeVal = c => c / 65535 * SIZE_FULL;
const posVal = c => c / 4095 * 2 - 1;

// Octant convention: octant 0 starts at the circle's leftmost point and the
// beam runs clockwise over the top, so 0x0F is the top half (as in the doc).
// In orbit phase φ the beam sits at (−cos φ, sin φ) = (sin θ, cos θ), θ = φ − 90°.

// ---------------------------------------------------------------------------
// Vector font: unit cell 1 wide, 2 high. L = line, A = arc (centre, radii, octant mask).
// ---------------------------------------------------------------------------
const L = (x1, y1, x2, y2) => ['L', x1, y1, x2, y2];
const A = (cx, cy, rx, ry, m) => ['A', cx, cy, rx, ry, m];
const FONT = {
  '0': [A(.5, 1, .5, 1, 0xFF)],
  '1': [L(.5, 0, .5, 2), L(.2, 1.7, .5, 2)],
  '2': [A(.5, 1.5, .5, .5, 0x1E), L(.854, 1.146, 0, 0), L(0, 0, 1, 0)],
  '3': [A(.5, 1.5, .5, .5, 0x3E), A(.5, .5, .5, .5, 0x7C)],
  '4': [L(.7, 0, .7, 2), L(.7, 2, 0, .6), L(0, .6, 1, .6)],
  '5': [L(.9, 2, .15, 2), L(.15, 2, .15, 1.03), A(.5, .6, .5, .6, 0x7E)],
  '6': [A(.5, .5, .5, .5, 0xFF), A(.5, 1, .5, 1, 0x87)],
  '7': [L(0, 2, 1, 2), L(1, 2, .3, 0)],
  '8': [A(.5, 1.55, .45, .45, 0xFF), A(.5, .55, .5, .55, 0xFF)],
  '9': [A(.5, 1.5, .5, .5, 0xFF), A(.5, 1, .5, 1, 0x78)],
  ':': [A(.2, .55, .08, .08, 0xFF), A(.2, 1.45, .08, .08, 0xFF)],
  '.': [A(.2, .08, .08, .08, 0xFF)],
  '-': [L(.15, 1, .85, 1)],
  '#': [L(.3, 0, .45, 2), L(.6, 0, .75, 2), L(0, .65, 1, .65), L(0, 1.35, 1, 1.35)],
  '+': [L(.5, .5, .5, 1.5), L(0, 1, 1, 1)],
  '/': [L(0, 0, 1, 2)],
  '_': [L(0, 0, 1, 0)],
  ',': [L(.3, .15, .15, -.25)],
  "'": [L(.5, 1.5, .5, 2)],
  '!': [L(.5, .6, .5, 2), A(.5, .08, .08, .08, 0xFF)],
  '?': [A(.5, 1.5, .5, .5, 0x1E), L(.854, 1.146, .5, .85), L(.5, .85, .5, .55), A(.5, .08, .08, .08, 0xFF)],
  ';': [A(.2, 1.45, .08, .08, 0xFF), L(.3, .6, .15, .2)],
  '"': [L(.2, 1.5, .2, 2), L(.45, 1.5, .45, 2)],
  '€': [A(.6, 1, .5, 1, 0xE7), L(0, 1.2, .75, 1.2), L(0, .8, .7, .8)],
  '(': [A(1, 1, .7, 1, 0xC3)],
  ')': [A(0, 1, .7, 1, 0x3C)],
  'A': [L(0, 0, .5, 2), L(.5, 2, 1, 0), L(.25, 1, .75, 1)],
  'B': [L(0, 0, 0, 2), L(0, 2, .5, 2), L(0, 1, .5, 1), L(0, 0, .5, 0), A(.5, 1.5, .5, .5, 0x3C), A(.5, .5, .5, .5, 0x3C)],
  'C': [A(.5, 1, .5, 1, 0xE7)],
  'D': [L(0, 0, 0, 2), A(0, 1, 1, 1, 0x3C)],
  'E': [L(0, 0, 0, 2), L(0, 2, 1, 2), L(0, 1, .7, 1), L(0, 0, 1, 0)],
  'F': [L(0, 0, 0, 2), L(0, 2, 1, 2), L(0, 1, .7, 1)],
  'G': [A(.5, 1, .5, 1, 0xF7), L(.55, 1, 1, 1)],
  'H': [L(0, 0, 0, 2), L(1, 0, 1, 2), L(0, 1, 1, 1)],
  'I': [L(.5, 0, .5, 2), L(.2, 2, .8, 2), L(.2, 0, .8, 0)],
  'J': [L(1, 2, 1, .5), A(.5, .5, .5, .5, 0x70)],
  'K': [L(0, 0, 0, 2), L(0, .7, 1, 2), L(.35, 1.15, 1, 0)],
  'L': [L(0, 2, 0, 0), L(0, 0, 1, 0)],
  'M': [L(0, 0, 0, 2), L(0, 2, .5, 1), L(.5, 1, 1, 2), L(1, 2, 1, 0)],
  'N': [L(0, 0, 0, 2), L(0, 2, 1, 0), L(1, 0, 1, 2)],
  'O': [A(.5, 1, .5, 1, 0xFF)],
  'P': [L(0, 0, 0, 2), L(0, 2, .5, 2), L(0, 1, .5, 1), A(.5, 1.5, .5, .5, 0x3C)],
  'Q': [A(.5, 1, .5, 1, 0xFF), L(.6, .4, 1.05, -.1)],
  'R': [L(0, 0, 0, 2), L(0, 2, .5, 2), L(0, 1, .5, 1), A(.5, 1.5, .5, .5, 0x3C), L(.45, 1, 1, 0)],
  'S': [A(.5, 1.5, .5, .5, 0xC7), A(.5, .5, .5, .5, 0x7C)],
  'T': [L(0, 2, 1, 2), L(.5, 2, .5, 0)],
  'U': [L(0, 2, 0, .5), L(1, 2, 1, .5), A(.5, .5, .5, .5, 0xF0)],
  'V': [L(0, 2, .5, 0), L(.5, 0, 1, 2)],
  'W': [L(0, 2, .25, 0), L(.25, 0, .5, 1.3), L(.5, 1.3, .75, 0), L(.75, 0, 1, 2)],
  'X': [L(0, 0, 1, 2), L(0, 2, 1, 0)],
  'Y': [L(0, 2, .5, 1), L(1, 2, .5, 1), L(.5, 1, .5, 0)],
  'Z': [L(0, 2, 1, 2), L(1, 2, 0, 0), L(0, 0, 1, 0)],
  // Lowercase: x-height 1.2, ascenders to 2, descenders to -0.7. Bowls are one ellipse.
  'a': [A(.5, .6, .5, .6, 0xFF), L(1, 0, 1, 1.2)],
  'b': [L(0, 0, 0, 2), A(.5, .6, .5, .6, 0xFF)],
  'c': [A(.5, .6, .5, .6, 0xE7)],
  'd': [L(1, 0, 1, 2), A(.5, .6, .5, .6, 0xFF)],
  'e': [L(0, .6, 1, .6), A(.5, .6, .5, .6, 0xEF)],
  'f': [L(.35, 0, .35, 1.6), A(.75, 1.6, .4, .4, 0x07), L(.05, 1.2, .7, 1.2)],
  'g': [A(.5, .6, .5, .6, 0xFF), L(1, 1.2, 1, -.2), A(.5, -.2, .5, .5, 0x70)],
  'h': [L(0, 0, 0, 2), A(.5, .7, .5, .5, 0x0F), L(1, .7, 1, 0)],
  'i': [L(.3, 0, .3, 1.2), A(.3, 1.6, .08, .08, 0xFF)],
  'j': [L(.6, 1.2, .6, -.2), A(.2, -.2, .4, .5, 0x70), A(.6, 1.6, .08, .08, 0xFF)],
  'k': [L(0, 0, 0, 2), L(0, .45, .9, 1.2), L(.3, .7, .9, 0)],
  'l': [L(.3, 0, .3, 2)],
  'm': [L(0, 0, 0, 1.2), A(.325, .8, .325, .4, 0x0F), L(.65, 0, .65, .8), A(.975, .8, .325, .4, 0x0F), L(1.3, .8, 1.3, 0)],
  'n': [L(0, 0, 0, 1.2), A(.5, .7, .5, .5, 0x0F), L(1, .7, 1, 0)],
  'o': [A(.5, .6, .5, .6, 0xFF)],
  'p': [L(0, -.7, 0, 1.2), A(.5, .6, .5, .6, 0xFF)],
  'q': [L(1, -.7, 1, 1.2), A(.5, .6, .5, .6, 0xFF)],
  'r': [L(0, 0, 0, 1.2), A(.5, .7, .5, .5, 0x07)],
  's': [A(.5, .9, .45, .3, 0xC7), A(.5, .3, .45, .3, 0x7C)],
  't': [L(.35, .3, .35, 1.7), A(.65, .3, .3, .3, 0xE0), L(0, 1.2, .8, 1.2)],
  'u': [L(0, 1.2, 0, .5), A(.5, .5, .5, .5, 0xF0), L(1, 1.2, 1, 0)],
  'v': [L(0, 1.2, .5, 0), L(.5, 0, 1, 1.2)],
  'w': [L(0, 1.2, .3, 0), L(.3, 0, .6, .9), L(.6, .9, .9, 0), L(.9, 0, 1.2, 1.2)],
  'x': [L(0, 0, 1, 1.2), L(0, 1.2, 1, 0)],
  'y': [L(0, 1.2, .46, 0), L(1, 1.2, .15, -.7)],
  'z': [L(0, 1.2, 1, 1.2), L(1, 1.2, 0, 0), L(0, 0, 1, 0)],
};
const GLYPH_W = { ':': .4, ';': .4, '.': .4, '"': .65, '€': 1.1, ' ': .6, i: .6, l: .6, j: .8, f: .9, r: .9, t: .9, m: 1.3, w: 1.2 };

// German and French letters: a base letter plus an accent above (a cedilla below). Accents sit
// over the glyph's middle, 0.2 above capitals and 0.25 above the x-height; one or two shapes each.
(() => {
  const dot = (x, y) => A(x, y, .08, .08, 0xFF);
  const ACC = {
    dia: (cx, y, w) => [dot(cx - .25 * Math.min(1, w + .2), y + .1), dot(cx + .25 * Math.min(1, w + .2), y + .1)],
    acute: (cx, y) => [L(cx - .12, y, cx + .14, y + .32)],
    grave: (cx, y) => [L(cx - .14, y + .32, cx + .12, y)],
    circ: (cx, y) => [L(cx - .22, y, cx, y + .3), L(cx, y + .3, cx + .22, y)],
    ced: cx => [L(cx, 0, cx, -.12), A(cx - .05, -.25, .17, .13, 0x78)],
  };
  const dotlessI = [L(.3, 0, .3, 1.2)];
  const make = (chars, base, acc) => {
    for (const ch of chars) {
      const b = base === 'i' ? dotlessI : FONT[base], w = GLYPH_W[base] ?? 1, cx = w / 2;
      const y = base === base.toUpperCase() ? 2.2 : 1.45;
      FONT[ch] = [...b, ...(acc === 'ced' ? ACC.ced(cx) : ACC[acc](cx, y, w))];
      if (GLYPH_W[base] !== undefined) GLYPH_W[ch] = w;
    }
  };
  for (const [acc, list] of Object.entries({
    dia: 'ÄAÖOÜUËEÏIŸYäaöoüuëeïiÿy', acute: 'ÉEée', grave: 'ÀAÈEÙUàaèeùu', circ: 'ÂAÊEÎIÔOÛUâaêeîiôoûu', ced: 'ÇCçc' }))
    for (let k = 0; k < list.length; k += 2) make(list[k], list[k + 1], acc);
  Object.assign(FONT, {
    'ß': [L(0, 0, 0, 1.6), A(.4, 1.6, .4, .4, 0x0F), L(.8, 1.6, .45, 1.2), A(.45, .6, .5, .6, 0x7C)],
    'Œ': [A(.6, 1, .6, 1, 0xC3), L(.6, 0, .6, 2), L(.6, 2, 1.4, 2), L(.6, 1, 1.2, 1), L(.6, 0, 1.4, 0)],
    'œ': [A(.4, .6, .4, .6, 0xFF), L(.8, .6, 1.6, .6), A(1.2, .6, .4, .6, 0xEF)],
    'Æ': [L(0, 0, .7, 2), L(.28, .8, .7, .8), L(.7, 0, .7, 2), L(.7, 2, 1.5, 2), L(.7, 1, 1.3, 1), L(.7, 0, 1.5, 0)],
    'æ': [A(.4, .6, .4, .6, 0xFF), L(.8, 0, .8, 1.2), L(.8, .6, 1.6, .6), A(1.2, .6, .4, .6, 0xEF)],
    '«': [L(.5, 1.4, .15, 1), L(.15, 1, .5, .6), L(.9, 1.4, .55, 1), L(.55, 1, .9, .6)],
    '»': [L(.1, 1.4, .45, 1), L(.45, 1, .1, .6), L(.5, 1.4, .85, 1), L(.85, 1, .5, .6)],
  });
  Object.assign(GLYPH_W, { 'Œ': 1.4, 'œ': 1.6, 'Æ': 1.5, 'æ': 1.6 });
})();
const glyphOf = ch => FONT[ch] || FONT[ch.toUpperCase()];   // a missing lowercase falls back to capitals

// ---------------------------------------------------------------------------
// Display list: what core 0 would send per shape (DAC codes, mux, mask, repeats)
// ---------------------------------------------------------------------------
class DisplayList {
  constructor(ox = 0, oy = 0) { this.items = []; this.ox = ox; this.oy = oy; }
  push(mux, ax, ay, cx, cy, mask, pathLen, bright) {
    const sx = sizeCode(ax), sy = sizeCode(ay), px = posCode(cx + this.ox), py = posCode(cy + this.oy);
    // Repeat long shapes so every shape gets about the same beam time per unit length.
    const orbits = clamp(Math.round(pathLen / LREF * bright), 1, 16);
    this.items.push({ mux, sx, sy, px, py, mask: mask & 255, orbits, pathLen,
      ax: sizeVal(sx), ay: sizeVal(sy), cx: posVal(px), cy: posVal(py) });
  }
  ellipse(cx, cy, rx, ry, mask = 0xFF, bright = 1) {
    if (!(mask & 255)) return;
    const per = Math.PI * (3 * (rx + ry) - Math.sqrt((3 * rx + ry) * (rx + 3 * ry)));
    this.push(MUX_COS, rx, ry, cx, cy, mask, per, bright);
  }
  circle(cx, cy, r, mask = 0xFF, bright = 1) { this.ellipse(cx, cy, r, r, mask, bright); }
  line(x1, y1, x2, y2, bright = 1) {
    const dx = (x2 - x1) / 2, dy = (y2 - y1) / 2, ax = Math.abs(dx), ay = Math.abs(dy);
    let mux;
    if (ay < 1e-9) mux = MUX_ZERO;
    else if (ax < 1e-9 || (dx > 0) === (dy > 0)) mux = MUX_SIN;
    else mux = MUX_NSIN;
    // Lit all orbit: the beam runs out and back, 2 × length per orbit.
    this.push(mux, ax, ay, (x1 + x2) / 2, (y1 + y2) / 2, 0xFF, 4 * Math.hypot(dx, dy), bright);
  }
  text(str, x, y, h, bright = 1) {
    str = String(str);
    const s = h / 2;
    let w = 0;
    for (const ch of str) w += (GLYPH_W[ch] ?? 1) + .5;
    w -= .5;
    let gx = x - w * s / 2;
    const gy = y - h / 2;
    for (const ch of str) {
      for (const p of glyphOf(ch) || []) {
        if (p[0] === 'L') this.line(gx + p[1] * s, gy + p[2] * s, gx + p[3] * s, gy + p[4] * s, bright);
        else this.ellipse(gx + p[1] * s, gy + p[2] * s, p[3] * s, p[4] * s, p[5], bright);
      }
      gx += ((GLYPH_W[ch] ?? 1) + .5) * s;
    }
  }
}
