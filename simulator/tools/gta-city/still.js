// GTA 1's city as lines: stills of a map from the game's own file, with the orbit counts.
//   node still.js [MAP.CMP] [x,y ...] [--height=20] [--scale=0.1] [--nowalls] [--nomiddles] [--nohidden] [--nowater] [--nobases] [--t=S] [--scope] [--game]
//   --game: the game's own picture beside it (gtaview.c, 640 x 480, the same camera and scale): <name>-game.png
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
const height = opt('height', 20), scale = opt('scale', 0.1), flags = (args.includes('--nowalls') ? 0 : 1) | (args.includes('--nomiddles') ? 0 : 2) | (args.includes('--nohidden') ? 0 : 4) | (args.includes('--nowater') ? 0 : 8) | (args.includes('--nobases') ? 0 : 16), GAME = args.includes('--game');
let game = null;
if (GAME) {   // the style file the map names (its header's byte 4): STYLE00n.GRY beside it
  const VIEW = path.join(OUT, 'gtaview'), style = path.join(path.dirname(map), `STYLE00${fs.readFileSync(map)[4]}.GRY`);   // (as STYLE below)
  execFileSync('cc', ['-std=c99', '-O2', '-Wall', '-Wextra', path.join(__dirname, 'gtaview.c'), '-lm', '-o', VIEW]);
  game = execFileSync(VIEW, [map, style, '640', '480', String(240 / 1.36)], { input: views.map(v => `${v.x} ${v.y} ${height} ${scale} 0\n`).join(''), maxBuffer: 1 << 30 });
}

const STYLE = path.join(path.dirname(map), `STYLE00${fs.readFileSync(map)[4]}.GRY`);   // the style the map names (its header's byte 4)
const o = execFileSync(HOST, [map, ...(fs.existsSync(STYLE) ? [STYLE] : [])], { input: views.map(v => `${v.x} ${v.y} ${height} ${scale} 0 ${flags} ${opt('t', 1)}\n`).join(''), maxBuffer: 1 << 28 });
let p = 0;
for (const v of views) {
  const n = o.readInt32LE(p), want = o.readInt32LE(p + 4); p += 8;
  const s = Array.from({ length: n }, () => { const r = { t: o[p] ? 'e' : 'l', mask: o[p + 1], part: o[p + 2], v: [0, 1, 2, 3].map(i => o.readFloatLE(p + 4 + 4 * i)) }; p += 20; return r; });
  const r = orbits(s), tot = r.lit + r.dark, name = `${path.basename(map, path.extname(map)).toLowerCase()}-${v.x}-${v.y}-${scale}`;
  png(phosphor(r, 900), 900, 900, path.join(OUT, name + '.png'));
  if (game) {
    const i = views.indexOf(v), g = game.subarray(i * 640 * 480 * 3, (i + 1) * 640 * 480 * 3), ph = phosphor(r, 480), out = Buffer.alloc(1120 * 480 * 3);
    for (let y = 0; y < 480; y++) for (let x = 0; x < 640; x++) {   // the clock's round screen
      const rr = Math.hypot(x + .5 - 320, y + .5 - 240) / (240 / 1.36), o = 3 * (y * 640 + x);
      if (Math.abs(rr - 1.3) < 0.006) { g[o] = (g[o] + 765) >> 2; g[o + 1] = (g[o + 1] + 765) >> 2; g[o + 2] = (g[o + 2] + 360) >> 2; }
    }
    for (let y = 0; y < 480; y++) { g.copy(out, y * 1120 * 3, y * 640 * 3, (y + 1) * 640 * 3); ph.copy(out, (y * 1120 + 640) * 3, y * 480 * 3, (y + 1) * 480 * 3); }
    png(out, 1120, 480, path.join(OUT, name + '-game.png'));
  }
  console.log(`${name}: ${tot} orbits (roofs, kerbs, shores, railway ${r.counts[2]}, dim corners, road markings, waves ${r.counts[3]}, blank moves ${r.dark}), ${n} strokes${want > n ? ` (${want - n} left out)` : ''}, ${tot <= 625 ? '50 Hz with ' + (625 - tot) + ' to spare' : (31250 / tot).toFixed(1) + ' Hz'}`);
}
