// The lean engine's strokes as pictures, of what lean_host wrote: node still.js FILE FRAME,FRAME... OUT_DIR
const fs = require('fs'), path = require('path');
const { orbits, phosphor, png } = require('../../../simulator/tools/orbit-game/orbits');
const [file, frames, out] = process.argv.slice(2), want = new Set(frames.split(',').map(Number)), b = fs.readFileSync(file), N = 720;
fs.mkdirSync(out, { recursive: true });
for (let p = 0; p + 16 <= b.length;) {
  const frame = b.readUInt32LE(p), n = b.readUInt32LE(p + 4), at = p + 16;
  p = at + 20 * n;
  if (!want.has(frame)) continue;
  const s = Array.from({ length: n }, (_, k) => { const o = at + 20 * k; return { t: b[o] ? 'e' : 'l', mask: b[o + 1], part: b[o + 2], light: b[o + 3] / 16, v: [0, 1, 2, 3].map(j => b.readFloatLE(o + 4 + 4 * j)) }; });
  const r = orbits(s, 1.3, 3, true), name = path.join(out, `frame-${String(frame).padStart(5, '0')}.png`);
  png(phosphor(r, N, true), N, N, name);
  console.log(`${name}: ${r.lit + r.dark} orbits, ${n} strokes, ${(31250 / (r.lit + r.dark)).toFixed(0)} Hz`);
}
