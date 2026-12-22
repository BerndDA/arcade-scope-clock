// The player against a stand-in for the clock on this Mac (port 5004 on 127.0.0.1; the real clock isn't asked): are its
// packets whole and in the protocol's form (firmware/controller/src/scenes/video.h), how many frames come, and how
// evenly? One frame of each kind to build/doom/still/check-*.png. Without a window or sound.
const fs = require('fs'), path = require('path'), dgram = require('dgram'), { spawn } = require('child_process');
const { orbits, phosphor, png } = require('../orbit-game/orbits');
const { DOOM, WAD } = require('./build');
const OUT = path.join(DOOM, 'still'), SECONDS = [9, 4];   // strokes (the title, then a demo), then DOOM_PICTURE
fs.mkdirSync(OUT, { recursive: true });
const frames = new Map(), done = [], bad = [];
let ended = 0;
const s = dgram.createSocket('udp4');
s.on('message', (b, from) => {
  const t = b.toString('latin1', 0, 4);
  if (t === 'SVU?') return s.send('SVU!', from.port, from.address);
  if (t === 'SVU.') { ended++; return; }
  if (t !== 'SVS1' && t !== 'SVU1') return bad.push('unknown ' + t);
  const no = b.readUInt32LE(4), all = b.readUInt16LE(12), shapes = t === 'SVS1';
  const first = b.readUInt16LE(shapes ? 14 : 16), n = b.readUInt16LE(shapes ? 16 : 18), head = shapes ? 22 : 36, size = shapes ? 10 : 64;
  if (b.length !== head + n * size || first + n > all || all > (shapes ? 1024 : 256)) return bad.push(`frame ${no}: ${b.length} bytes, ${first} + ${n} of ${all}`);
  if (!frames.has(no)) frames.set(no, { shapes, all, got: 0, at: performance.now(), show: b.readUInt32LE(8), head: Buffer.from(b.subarray(0, head)), data: Buffer.alloc(all * size) });
  const f = frames.get(no);
  b.copy(f.data, first * size, head); f.got += n;
});
s.bind(5004, '127.0.0.1', () => run(0));
function run(k) {
  const p = spawn(path.join(DOOM, 'obj-sound', 'doom_play'), ['-iwad', WAD, '-config', path.join(OUT, 'check.cfg'), '-nosound', ...process.argv.slice(2)], { cwd: OUT, stdio: ['ignore', 'ignore', 'inherit'], env: { ...process.env, DOOM_CLOCK: '127.0.0.1', ...(k ? { DOOM_PICTURE: '1' } : {}), SDL_VIDEODRIVER: 'dummy', SDL_AUDIODRIVER: 'dummy' } });
  let early = true;
  p.on('exit', c => { if (early) { console.error(`Doom ended early (${c})`); process.exit(1); } });
  setTimeout(() => { early = false; p.kill('SIGINT'); setTimeout(() => { p.kill('SIGKILL'); done.push(new Map(frames)); frames.clear(); k ? report() : run(1); }, 500); }, SECONDS[k] * 1000);
}
function report() {
  s.close();
  const all = done.flatMap(m => [...m.values()]), sh = all.filter(f => f.shapes), pic = all.filter(f => !f.shapes), torn = all.filter(f => f.got !== f.all).length;
  const gap = done.flatMap(m => { const a = [...m.values()]; return a.slice(1).map((f, i) => f.show - a[i].show); }).sort((a, b) => a - b);
  console.log(`${all.length} frames in ${SECONDS[0]} + ${SECONDS[1]} s: ${sh.length} of shapes, ${pic.length} pictures; ${torn} not whole, ${bad.length} bad packets${bad.length ? ' (' + bad[0] + ')' : ''}; ended with ${ended} x "SVU."`);
  console.log(`ms from frame to frame: median ${gap[gap.length >> 1]}, 99 % ${gap[gap.length * .99 | 0]}, most ${gap[gap.length - 1]}`);
  let most = 0, late = null;
  for (const f of sh) {
    f.s = Array.from({ length: f.all }, (_, i) => { const d = f.data.subarray(10 * i); return { t: d[0] & 1 ? 'e' : 'l', part: d[0] & 0x80 ? 3 : 2, mask: d[1], v: [0, 1, 2, 3].map(k => d.readInt16LE(2 + 2 * k) / 8192) }; });
    const r = orbits(f.s, 1.3, f.head.readUInt16LE(20) / 16);
    most = Math.max(most, r.lit + r.dark); late = r;
  }
  console.log(`the most orbits a frame: ${most} (35 Hz: 892)`);
  if (late) png(phosphor(late, 600), 600, 600, path.join(OUT, 'check-shapes.png'));
  if (pic.length) {
    const f = pic[pic.length >> 1], N = 600, g = Buffer.alloc(N * N * 3), a = f.head.readFloatLE(24), b = f.head.readFloatLE(28), c = f.head.readFloatLE(32), A = new Float32Array(N * N);
    for (let i = 0; i < f.all; i++) for (let k = 0; k < 512; k++) if (f.data[64 * i + (k >> 3)] >> (k & 7) & 1) {
      const q = (k + .5) / 256 * Math.PI, x = -a * Math.cos(q), y = b * (1 - (2 * i + 1) / f.all) + c * Math.sin(q), u = N / 2 + x / 1.36 * N / 2 | 0, v = N / 2 - y / 1.36 * N / 2 | 0;
      A[v * N + u] += 1;
    }
    for (let i = 0; i < N * N; i++) { const l = 1 - Math.exp(-A[i] / 2); g[3 * i] = 150 * l; g[3 * i + 1] = 255 * l; g[3 * i + 2] = 165 * l; }
    png(g, N, N, path.join(OUT, 'check-picture.png'));
  }
  process.exit(bad.length || torn || ended !== 6 || most > 892 || !sh.length || !pic.length ? 1 : 0);
}
