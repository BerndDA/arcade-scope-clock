// GTA 1's city as lines: stills of a map from the game's own file, with the orbit counts.
//   node still.js [MAP.CMP] [x,y ...] [--height=20] [--scale=0.1] [--nowalls] [--scope]
// The game is yours to bring (build/gta/cd: GTADATA/NYC.CMP by default); the pictures go to build/gta/still.
const fs = require('fs'), path = require('path'), { execFileSync } = require('child_process');
const { orbits, phosphor, png } = require('../orbit-game/orbits');
const ROOT = path.join(__dirname, '..', '..', '..'), OUT = path.join(ROOT, 'build', 'gta', 'still'), HOST = path.join(OUT, 'gtacity_host');
fs.mkdirSync(OUT, { recursive: true });
execFileSync('cc', ['-std=c99', '-O2', '-Wall', '-Wextra', '-Wdouble-promotion', path.join(__dirname, 'gtacity_host.c'), path.join(__dirname, 'gtacity.c'), '-lm', '-o', HOST]);

const args = process.argv.slice(2), opt = (k, d) => { const a = args.find(s => s.startsWith(`--${k}=`)); return a ? +a.split('=')[1] : d; };
const map = args.find(a => /\.cmp$/i.test(a)) || path.join(ROOT, 'build', 'gta', 'cd', 'GTADATA', 'NYC.CMP');
const spots = args.filter(a => /^[\d.]+,[\d.]+$/.test(a)).map(a => a.split(',').map(Number));
const views = (spots.length ? spots : [[92, 150], [128, 64], [40, 200], [200, 200]]).map(([x, y]) => ({ x, y }));
const height = opt('height', 20), scale = opt('scale', 0.1), flags = args.includes('--nowalls') ? 0 : 1;

const o = execFileSync(HOST, [map], { input: views.map(v => `${v.x} ${v.y} ${height} ${scale} 0 ${flags}\n`).join(''), maxBuffer: 1 << 28 });
let p = 0;
for (const v of views) {
  const n = o.readInt32LE(p); p += 4;
  const s = Array.from({ length: n }, () => { const r = { t: o[p] ? 'e' : 'l', mask: o[p + 1], part: o[p + 2], v: [0, 1, 2, 3].map(i => o.readFloatLE(p + 4 + 4 * i)) }; p += 20; return r; });
  const r = orbits(s), tot = r.lit + r.dark, name = `${path.basename(map, path.extname(map)).toLowerCase()}-${v.x}-${v.y}-${scale}`;
  png(phosphor(r, 900), 900, 900, path.join(OUT, name + '.png'));
  console.log(`${name}: ${tot} orbits (roofs and kerbs ${r.counts[2]}, walls ${r.counts[3]}, blank moves ${r.dark}), ${n} strokes, ${tot <= 625 ? '50 Hz with ' + (625 - tot) + ' to spare' : (31250 / tot).toFixed(1) + ' Hz'}`);
}
