// All eight drivers from five sides as one picture, build/snes/still/drivers.png: node drivers.js [SIZE]   (3: large)
const path = require('path'), { execFileSync } = require('child_process');
const { build, SNES } = require('./build'), { orbits, phosphor, png } = require('../orbit-game/orbits');
const o = execFileSync(build('drivers_host', ['drivers_host.c', 'smklines.c', 'smkdrivers.c']), [process.argv[2] || '3'], { maxBuffer: 1 << 26 });
const N = 300, CUT = 200, W = 8 * CUT, H = 5 * CUT, all = Buffer.alloc(W * H * 3);
let p = 0; const count = [];
for (let d = 0; d < 8; d++) for (let a = 0; a < 5; a++) {
  const n = o.readInt32LE(p); p += 4;
  const s = Array.from({ length: n }, () => { const r = { t: o[p] ? 'e' : 'l', mask: o[p + 1], part: o[p + 2], v: [0, 1, 2, 3].map(k => o.readFloatLE(p + 4 + 4 * k)) }; p += 20; return r; }).filter(r => r.part === 0 && Math.abs(r.v[0]) < 1.2);
  const kart = s.filter(r => !(r.t === 'e' && Math.abs(r.v[2] - .022) < 1e-4));   // not the map's mark
  const r = orbits(kart), b = phosphor(r, N, false); count.push(r.lit);
  for (let y = 0; y < CUT; y++) b.copy(all, 3 * ((a * CUT + y) * W + d * CUT), 3 * ((y + 40) * N + 50), 3 * ((y + 40) * N + 50 + CUT));
}
png(all, W, H, path.join(SNES, 'still', 'drivers.png'));
console.log(`orbits a kart: ${Math.min(...count)} to ${Math.max(...count)}`);
