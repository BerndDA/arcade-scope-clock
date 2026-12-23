// Stills of the Pico's scenes, made on the Mac:   node tools/still.js SCENES-FILE OUT-DIR [--scope]
const fs = require('fs'), path = require('path');
const { orbits, phosphor, png } = require('../../../simulator/tools/orbit-game/orbits');
const wide = process.argv.includes('--scope'), [file, out] = process.argv.slice(2).filter(a => a[0] !== '-'), o = fs.readFileSync(file), N = 480;
fs.mkdirSync(out, { recursive: true });
for (let p = 0; p < o.length;) {
  const f = o.readInt32LE(p), n = o.readInt32LE(p + 4); p += 8;
  const s = Array.from({ length: n }, (_, i) => { const q = p + 20 * i; return { t: o[q] ? 'e' : 'l', mask: o[q + 1], part: o[q + 2], v: [0, 1, 2, 3].map(k => o.readFloatLE(q + 4 + 4 * k)) }; });
  p += 20 * n;
  const q = orbits(s, wide ? 0 : 1.3);
  png(phosphor(q, N, !wide), N, N, path.join(out, f + '.png'));
  console.log(`${f}: ${n} strokes, ${q.lit + q.dark} orbits`);
}
