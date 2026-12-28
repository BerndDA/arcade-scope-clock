// Wolfenstein 3D as strokes: stills with their orbit counts, the game's own picture beside them.
//   node still.js                          a few places in episode 1, level 1
//   node still.js x,y,degrees ...          other places (tiles; 0 east, 90 north); --level=0..9, --skill=baby|easy|normal|hard
//   node still.js --demo=0 --frames=100,300  the game's own demo 0 to 3 at these frames (17.5 a second)
//   node still.js --demo=0 --stats         the counts over the whole demo, no pictures
//   node still.js --screens                title, menus and a level's end: screen-*.png, all of them in screens.png
//   node still.js --sheet                  walls and sprites: the game's picture, its lines beside it
// --wide: for a scope's screen. --stones=0: plain walls without their joints (else as the detail has it). --detail=0..2: how far away one sees what is on the walls (wolflines.h; else 1). Engine and data: build/wolf (make get); pictures to build/wolf/still.
const fs = require('fs'), path = require('path'), { execFileSync } = require('child_process');
const { orbits, phosphor, png } = require('../orbit-game/orbits');
const { host, WOLF, DATA } = require('./build');
const OUT = path.join(WOLF, 'still'), RUN = path.join(WOLF, 'run');
fs.mkdirSync(OUT, { recursive: true }); fs.mkdirSync(RUN, { recursive: true });
const args = process.argv.slice(2), opt = (k, d) => { const a = args.find(s => s.startsWith(`--${k}=`)); return a ? a.split('=')[1] : d; };
if (args.includes('--sheet')) { require('./sheet')(host(), OUT, RUN); process.exit(); }
const demo = opt('demo', ''), level = opt('level', '0'), STATS = args.includes('--stats'), WIDE = args.includes('--wide'), SCREENS = args.includes('--screens');
const NAMES = ['title', 'credits', 'rated', 'scores', 'main', 'episode', 'newgame', 'sound', 'control', 'load', 'quit', 'paused', 'psyched', 'end1', 'end2'], made = [];   // wolf_host.cpp, all_screens
const places = args.filter(a => /^-?[\d.]+,-?[\d.]+,-?[\d.]+$/.test(a)), spots = demo || SCREENS ? [] : places.length ? places : ['29.5,57.5,0', '34.5,48.5,90', '39.5,36.5,180', '41.5,34.5,45'];
const what = SCREENS ? 'screens' : demo ? `demo${demo}:${STATS ? 'all' : opt('frames', '60,150,300,450')}` : opt('frames', '8');
const file = path.join(OUT, `out-${process.pid}.bin`), bytes = STATS ? 0 : 640 * 400 * 4, got = [];
const said = execFileSync('sh', ['-c', 'exec "$0" "$@" 2>&1 >/dev/null', process.env.WOLF_HOST || host(), file, what, ...spots, '--', '--configdir', RUN, '--nowait', ...(demo ? ['--demotest'] : ['--tedlevel', level, `--${opt('skill', 'hard')}`])].filter(a => !(demo && a === '--nowait')), { cwd: DATA, env: { ...process.env, ...(opt('stones', '') ? { WOLFLINES_STONES: opt('stones') } : {}), ...(opt('detail', '') ? { WOLFLINES_DETAIL: opt('detail') } : {}), ...(WIDE ? { WOLFLINES_WIDE: '1' } : {}) }, timeout: 20000 });
const b = fs.readFileSync(file); fs.unlinkSync(file);
for (let p = 0, i = 0; p + 16 <= b.length; i++) {
  const [frame, n, want, us] = [0, 4, 8, 12].map(k => b.readUInt32LE(p + k)); p += 16;
  if (p + 20 * n + bytes > b.length) break;
  const s = Array.from({ length: n }, (_, k) => { const o = p + 20 * k; return { t: b[o] ? 'e' : 'l', mask: b[o + 1], part: b[o + 2], light: b[o + 3] / 16, v: [0, 1, 2, 3].map(j => b.readFloatLE(o + 4 + 4 * j)) }; });
  p += 20 * n;
  const r = orbits(s, WIDE ? 9 : 1.3, 3, true), tot = r.lit + r.dark;
  got.push({ frame, tot, n: want, us });
  if (STATS) continue;
  const name = (SCREENS ? `screen-${NAMES[i]}` : demo ? `demo${demo}-${frame}` : `level${level}-${(spots[i] || frame + '').replace(/,/g, '_')}`) + (WIDE ? '-wide' : '') + (opt('stones', '') ? `-stones${opt('stones')}` : '') + (opt('detail', '') ? `-detail${opt('detail')}` : ''), N = 720, W = 960, out = Buffer.alloc((W + N) * N * 3), ph = phosphor(r, N, !WIDE);
  for (let y = 0; y < N; y++) {
    for (let x = 0; x < W; x++) { const o = p + 4 * ((y * 400 / N | 0) * 640 + (x * 640 / W | 0)), q = 3 * (y * (W + N) + x); out[q] = b[o + 2]; out[q + 1] = b[o + 1]; out[q + 2] = b[o]; }   // 4:3, as on a monitor
    if (WIDE) for (let x = 0; x < N; x++) { const X = Math.abs((x + .5) / N * 2 - 1) * 1.36, Y = Math.abs((y + .5) / N * 2 - 1) * 1.36, d = 1.36 * 2 / N; if (X < 1.32 + d && Y < 1.06 + d && (X >= 1.32 || Y >= 1.06)) ph.fill(60, 3 * (y * N + x), 3 * (y * N + x) + 3); }   // a scope's 10 x 8 cm
    ph.copy(out, (y * (W + N) + W) * 3, y * N * 3, (y + 1) * N * 3);
  }
  png(out, W + N, N, path.join(OUT, name + '.png')); made.push(path.join(OUT, name + '.png'));
  console.log(`${name}: ${tot} orbits (weapon, status ${r.counts[0]}, things ${r.counts[1]}, walls ${r.counts[2]}, dim ${r.counts[3]}, blank moves ${r.dark}), ${n} strokes${want > n ? ` (${want - n} left out)` : ''}, ${(31250 / tot).toFixed(0)} Hz, ${us} us`);
  p += bytes;
}
if (STATS) {
  const q = (k, f) => { const a = got.map(x => x[k]).sort((x, y) => x - y); return a[Math.min(a.length - 1, a.length * f | 0)]; };
  console.log(`demo ${demo}: ${got.length} frames; ${String(said).trim()}`);
  for (const k of ['tot', 'n', 'us']) console.log(`  ${{ tot: 'orbits', n: 'strokes', us: 'microseconds' }[k]}: median ${q(k, .5)}, 95 % ${q(k, .95)}, most ${q(k, 1)}`);
  const left = got.map(x => 625 - x.tot).sort((x, y) => x - y);
  console.log(`  left at 50 Hz: median ${left[left.length >> 1]}, in 95 % of frames at least ${left[left.length * .05 | 0]}, least ${left[0]}`);
  for (const [hz, m] of [[50, 625], [35, 892]]) console.log(`  over ${m} orbits (${hz} Hz): ${(100 * got.filter(x => x.tot > m).length / got.length).toFixed(1)} %`);
}
if (SCREENS) execFileSync('ffmpeg', ['-loglevel', 'error', '-y', ...made.flatMap(f => ['-i', f]), '-filter_complex', `${made.map((f, i) => `[${i}]scale=560:-1[s${i}]`).join(';')};${made.map((f, i) => `[s${i}]`).join('')}xstack=inputs=${made.length}:layout=${made.map((f, i) => `${[0, 'w0', 'w0+w0'][i % 3]}_${Array(i / 3 | 0).fill('h0').join('+') || 0}`).join('|')}:fill=black`, '-frames:v', '1', path.join(OUT, `screens${WIDE ? '-wide' : ''}.png`)]);
