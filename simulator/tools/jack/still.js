// Jack in the Dark as strokes: stills with their orbit counts, the game's own picture beside them.
//   node still.js --frames=100,300 --keys=U60,L20,.30   the game after so many ticks (60 a second), with these keys (jack_host.cpp)
//   node still.js --stats --keys=...                    the counts over all these frames, no pictures
//   node still.js --rooms                               all cameras' pictures, nobody in them; all in rooms.png
// --wide: for a scope's screen. --room=300: the orbits for a room's lines. Engine and data: build/jack (make get); pictures to build/jack/still.
const fs = require('fs'), path = require('path'), { execFileSync } = require('child_process');
const { orbits, phosphor, png } = require('../orbit-game/orbits');
const { host, JACK, DATA } = require('./build');
const OUT = path.join(JACK, 'still');
fs.mkdirSync(OUT, { recursive: true });
const args = process.argv.slice(2), opt = (k, d) => { const a = args.find(s => s.startsWith(`--${k}=`)); return a ? a.split('=')[1] : d; };
const STATS = args.includes('--stats'), ROOMS = args.includes('--rooms'), WIDE = args.includes('--wide');
const file = path.join(OUT, `out-${process.pid}.bin`), bytes = STATS ? 0 : 640 * 400 * 4, got = [], made = [];
execFileSync(process.env.JACK_HOST || host(), [file, STATS ? 'all' : ROOMS ? 'rooms' : opt('frames', '100,300,600'), opt('keys', STATS ? '.600' : '')], { cwd: DATA, env: { ...process.env, ...(WIDE ? { JACKLINES_WIDE: '1' } : {}), ...(opt('room', '') ? { JACKLINES_ROOM: opt('room') } : {}) }, stdio: ['ignore', 'ignore', 'inherit'], timeout: 120000 });
const b = fs.readFileSync(file); fs.unlinkSync(file);
for (let p = 0; p + 16 <= b.length;) {
  const [frame, n, , us] = [0, 4, 8, 12].map(k => b.readUInt32LE(p + k)); p += 16;
  if (p + 20 * n + bytes > b.length) break;
  const s = Array.from({ length: n }, (_, k) => { const o = p + 20 * k; return { t: b[o] ? 'e' : 'l', mask: b[o + 1], part: b[o + 2], light: b[o + 3] / 16, v: [0, 1, 2, 3].map(j => b.readFloatLE(o + 4 + 4 * j)) }; });
  p += 20 * n;
  const r = orbits(s, WIDE ? 9 : 1.3, 3, true), tot = r.lit + r.dark;
  got.push({ tot, n, us });
  if (STATS) continue;
  const name = `${ROOMS ? 'room' : 'frame'}-${String(frame).padStart(ROOMS ? 2 : 5, '0')}${WIDE ? '-wide' : ''}`, N = 720, W = 960, out = Buffer.alloc((W + N) * N * 3), ph = phosphor(r, N, !WIDE);
  for (let y = 0; y < N; y++) {
    for (let x = 0; x < W; x++) { const o = p + 4 * ((y * 400 / N | 0) * 640 + (x * 640 / W | 0)), q = 3 * (y * (W + N) + x); out[q] = b[o + 2]; out[q + 1] = b[o + 1]; out[q + 2] = b[o]; }   // 4:3, as on a monitor
    ph.copy(out, (y * (W + N) + W) * 3, y * N * 3, (y + 1) * N * 3);
  }
  made.push(path.join(OUT, name + '.png'));
  png(out, W + N, N, made[made.length - 1]);
  console.log(`${name}: ${tot} orbits (texts ${r.counts[0]}, figures ${r.counts[1]}, room ${r.counts[3]}, blank moves ${r.dark}), ${n} strokes, ${(31250 / tot).toFixed(0)} Hz, ${us} us`);
  p += bytes;
}
if (STATS) {
  const q = (k, f) => { const a = got.map(x => x[k]).sort((x, y) => x - y); return a[Math.min(a.length - 1, a.length * f | 0)]; };
  console.log(`${got.length} frames`);
  for (const k of ['tot', 'n', 'us']) console.log(`  ${{ tot: 'orbits', n: 'strokes', us: 'microseconds' }[k]}: median ${q(k, .5)}, 95 % ${q(k, .95)}, most ${q(k, 1)}`);
  for (const [hz, m] of [[50, 625], [35, 892]]) console.log(`  over ${m} orbits (${hz} Hz): ${(100 * got.filter(x => x.tot > m).length / got.length).toFixed(1)} %`);
}
if (ROOMS && made.length > 1) execFileSync('ffmpeg', ['-loglevel', 'error', '-y', ...made.flatMap(f => ['-i', f]), '-filter_complex', `${made.map((f, i) => `[${i}]scale=560:-1[s${i}]`).join(';')};${made.map((f, i) => `[s${i}]`).join('')}xstack=inputs=${made.length}:layout=${made.map((f, i) => `${[0, 'w0', 'w0+w0'][i % 3]}_${Array(i / 3 | 0).fill('h0').join('+') || 0}`).join('|')}:fill=black`, '-frames:v', '1', path.join(OUT, `rooms${WIDE ? '-wide' : ''}.png`)]);
