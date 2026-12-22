// Doom as strokes: stills with their orbit counts, Doom's own picture beside them.
//   node still.js                          a few places in E1M1
//   node still.js x,y,degrees ...          other places (map units; 0 east, 90 north); --map=1,3 another level, --skill=1..5, --nomonsters
//   node still.js --menus                  the title and the menus
//   node still.js @EDDDN                   the screen these keys lead to from the start of a level (E Esc, N Enter, T Tab, U D R arrows)
//   node still.js --demo=1 --tics=350,700  the game's own demo 1 to 3 at these tics (35 a second)
//   node still.js --demo=1 --stats         the counts over the whole demo, no pictures
// Doom's source: build/doom/doomgeneric, its shareware WAD: build/doom/wad/doom1.wad (README.md); pictures to build/doom/still.
const fs = require('fs'), path = require('path'), { execFileSync } = require('child_process');
const { orbits, phosphor, png } = require('../orbit-game/orbits');
const { build, DOOM, WAD } = require('./build');
const OUT = path.join(DOOM, 'still');
fs.mkdirSync(OUT, { recursive: true });
const HOST = build('doom_host', ['doom_host.c']);

// The title and the menus, by the keys that lead there
const MENUS = { title: '@', main: '@E', episode: '@N', skill: '@N', options: '@EEDN', sound: '@UN', quit: '@EEUUN', load: '@nEUUUN' };
const args = process.argv.slice(2), opt = (k, d) => { const a = args.find(s => s.startsWith(`--${k}=`)); return a ? a.split('=')[1] : d; };
const SCREENS = args.includes('--menus');
const demo = opt('demo', ''), map = opt('map', '1,1').split(','), STATS = args.includes('--stats');
const places = args.filter(a => /^@|^-?[\d.]+,-?[\d.]+,-?[\d.]+$/.test(a));
const E1M1 = ['1056,-3616,90', '1500,-3300,60', '1880,-3250,45', '2900,-3200,100', '3000,-4300,60', '3350,-3500,180'];
const spots = SCREENS ? Object.values(MENUS) : demo ? [] : places.length ? places : E1M1;
const tics = demo ? (STATS ? 'all' : opt('tics', '350,700,1050,1400')) : SCREENS ? '40' : '60';
const file = path.join(OUT, `out-${process.pid}.bin`);
const bytes = STATS ? 0 : 640 * 400 * 4;
const got = [];
try {
  execFileSync(HOST, [file, tics, ...spots, '--', '-iwad', WAD, '-config', path.join(OUT, 'doom.cfg'), ...(demo ? ['-playdemo', `demo${demo}`] : SCREENS ? [] : ['-warp', ...map, '-skill', opt('skill', '4'), ...(args.includes('--nomonsters') ? ['-nomonsters'] : [])])], { cwd: OUT, stdio: ['ignore', 'ignore', 'pipe'] });
} catch (e) { if (!demo) { console.error(String(e.stderr)); throw e; } }   // a demo's end quits Doom
const fd = fs.openSync(file, 'r'), size = fs.fstatSync(fd).size;
for (let p = 0, i = 0; p + 16 <= size; i++) {
  const h = Buffer.alloc(16); fs.readSync(fd, h, 0, 16, p); p += 16;
  const [tic, n, want, us] = [0, 4, 8, 12].map(k => h.readUInt32LE(k)), b = Buffer.alloc(20 * n);
  if (p + 20 * n + bytes > size) break;
  fs.readSync(fd, b, 0, b.length, p); p += b.length;
  const s = Array.from({ length: n }, (_, k) => ({ t: b[20 * k] ? 'e' : 'l', mask: b[20 * k + 1], part: b[20 * k + 2], v: [0, 1, 2, 3].map(j => b.readFloatLE(20 * k + 4 + 4 * j)) }));
  const r = orbits(s), tot = r.lit + r.dark;
  got.push({ tic, tot, n: want, us });
  if (!STATS) {
    const g = Buffer.alloc(bytes); fs.readSync(fd, g, 0, bytes, p);
    const name = SCREENS ? 'menu-' + Object.keys(MENUS)[i] : demo ? `demo${demo}-${tic}` : `e${map[0]}m${map[1]}-${spots[i].replace(/,/g, '_')}`, N = 720, W = 960, out = Buffer.alloc((W + N) * N * 3), ph = phosphor(r, N);
    for (let y = 0; y < N; y++) {
      for (let x = 0; x < W; x++) { const o = 4 * ((y * 400 / N | 0) * 640 + (x * 640 / W | 0)), q = 3 * (y * (W + N) + x); out[q] = g[o + 2]; out[q + 1] = g[o + 1]; out[q + 2] = g[o]; }   // 4:3, as on a monitor
      ph.copy(out, (y * (W + N) + W) * 3, y * N * 3, (y + 1) * N * 3);
    }
    png(out, W + N, N, path.join(OUT, name + '.png'));
    console.log(`${name}: ${tot} orbits (weapon, status ${r.counts[0]}, things ${r.counts[1]}, walls ${r.counts[2]}, dim ${r.counts[3]}, blank moves ${r.dark}), ${n} strokes${want > n ? ` (${want - n} left out)` : ''}, ${(31250 / tot).toFixed(0)} Hz, ${us} us`);
  }
  p += bytes;
}
fs.closeSync(fd); fs.unlinkSync(file);
if (STATS) {
  const q = (k, f) => { const a = got.map(x => x[k]).sort((x, y) => x - y); return a[Math.min(a.length - 1, a.length * f | 0)]; };
  console.log(`demo ${demo}: ${got.length} frames`);
  for (const k of ['tot', 'n', 'us']) console.log(`  ${{ tot: 'orbits', n: 'strokes', us: 'microseconds' }[k]}: median ${q(k, .5)}, 95 % ${q(k, .95)}, most ${q(k, 1)}`);
  for (const [hz, m] of [[50, 625], [35, 892], [25, 1250]]) console.log(`  over ${m} orbits (${hz} Hz): ${(100 * got.filter(x => x.tot > m).length / got.length).toFixed(1)} %`);
}
