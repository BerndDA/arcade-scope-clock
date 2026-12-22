// Doom on the tube as a film: node tools/film.js film_host sounds.bin out.mp4 [size].
// DOOMLINES_WIDE=1: as on a scope's screen of 10 x 8 cm. test/film_host.c plays the
// script below and gives each tic's strokes and sound; here they become the clock's orbits and those the phosphor's light.
const fs = require('fs'), path = require('path'), os = require('os'), { spawn, execFileSync } = require('child_process');
const { Worker, isMainThread, parentPort, workerData } = require('worker_threads');
const HZ = 35, SAMPLES = 315, LIMIT = 850, WIDE = !!process.env.DOOMLINES_WIDE;     // src/picture.c's
const SCRIPT = ['wait=95', 'kE', 'wait=28', 'kD', 'wait=8', 'kU', 'wait=14', 'kN', 'wait=22', 'kN', 'wait=20', 'kD', 'wait=9', 'kU', 'wait=14', 'kN',
  'wait=20', 'dU', 'wait=40', 'dL', 'wait=9', 'uL', 'wait=26', 'uU', 'dF', 'wait=30', 'uF', 'kT', 'wait=32', 'kT', 'wait=4',
  'demo=1,1750,2085', 'demo=2,285,485', 'demo=3,140,420', 'demo=3,1400,1540', 'demo=2,3570,3790'];

if (isMainThread) {
  const [host, wad, out, size = '1080'] = process.argv.slice(2), N = +size, M = WIDE ? N * 5 / 4 : N, raw = out + '.raw', pcm = out + '.pcm';
  fs.mkdirSync(path.dirname(out), { recursive: true });
  execFileSync(host, [wad, raw, ...SCRIPT], { stdio: ['ignore', 'ignore', 'inherit'] });
  const b = fs.readFileSync(raw), at = [], sound = [];
  for (let p = 0; p < b.length;) { at.push(p); p += 4 + 20 * b.readUInt32LE(p); sound.push(b.subarray(p, p + SAMPLES)); p += SAMPLES; }
  fs.writeFileSync(pcm, Buffer.concat(sound));
  const T = at.length / HZ, ff = spawn('ffmpeg', ['-loglevel', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', `${M}x${N}`, '-r', HZ, '-i', '-', '-f', 'u8', '-ar', HZ * SAMPLES, '-ac', 1, '-i', pcm,
    '-vf', `fade=in:d=0.5,fade=out:st=${(T - 0.8).toFixed(2)}:d=0.8`, '-af', `aresample=44100,afade=out:st=${(T - 0.8).toFixed(2)}:d=0.8`,
    '-c:v', 'libx264', '-crf', 20, '-preset', 'medium', '-pix_fmt', 'yuv420p', '-c:a', 'aac', '-b:a', '128k', '-movflags', '+faststart', out].map(String), { stdio: ['pipe', 'inherit', 'inherit'] });
  const done = new Map(), n = Math.max(2, os.cpus().length - 3);
  let next = 0, write = 0, most = 0, over = 0;
  const workers = Array.from({ length: n }, () => new Worker(__filename, { workerData: { raw, at, N, M }, argv: WIDE ? ['--scope'] : [] }));
  const give = w => { if (next < at.length && next < write + 6 * n) { w.idle = false; w.postMessage(next++); } else w.idle = true; };
  let busy = false;
  async function flush() {
    if (busy) return;
    busy = true;
    while (done.has(write)) { const f = done.get(write); done.delete(write++); if (!ff.stdin.write(f)) await new Promise(r => ff.stdin.once('drain', r)); }
    busy = false;
    for (const w of workers) if (w.idle) give(w);
    if (write === at.length) { ff.stdin.end(); for (const w of workers) w.terminate(); }
  }
  for (const w of workers) { w.on('message', ({ i, f, lit }) => { most = Math.max(most, lit); over += lit > LIMIT; done.set(i, Buffer.from(f)); give(w); flush(); }); w.on('error', e => { throw e; }); give(w); }
  ff.on('close', c => { fs.unlinkSync(raw); fs.unlinkSync(pcm); console.log(`${out}: ${T.toFixed(1)} s, ${at.length} frames, at most ${most} orbits, ${over} frames made darker`); process.exit(c); });
} else {
  const { orbits, GX, GY } = require('../../../simulator/tools/orbit-game/orbits');
  const { raw, at, N, M } = workerData, b = fs.readFileSync(raw), S = N / 2 / (WIDE ? 1.08 : 1.36), ROUND = WIDE ? 0 : 1.3, sig = 0.0055 * S, R = Math.ceil(3 * sig);
  const kernel = Float32Array.from({ length: 2 * R + 1 }, (_, i) => Math.exp(-((i - R) ** 2) / (2 * sig * sig)));
  const A = new Float32Array(M * N), B = new Float32Array(M * N);
  let counted = 0;
  const list = i => {
    const n = b.readUInt32LE(at[i]), s = Array.from({ length: n }, (_, k) => { const p = at[i] + 4 + 20 * k; return { t: b[p] ? 'e' : 'l', mask: b[p + 1], part: b[p + 2], light: b[p + 3] / 16, v: [0, 1, 2, 3].map(j => b.readFloatLE(p + 4 + 4 * j)) }; });
    let bright = 3, r = orbits(s, ROUND);
    counted = r.lit;
    while (r.lit > LIMIT && bright > 0.5) r = orbits(s, ROUND, bright -= 0.125);
    return r.items;
  };
  const light = (items, k) => {     // each orbit's light, spread over its path in time
    for (const it of items) {
      const cx = (it.px / 4095 * 2 - 1) / GX, cy = (it.py / 4095 * 2 - 1) / GY, steps = Math.max(64, Math.ceil(Math.max(it.ax, it.ay) * S * 5) + 7 & ~7), e = k * it.rep / steps;
      for (let j = 0; j < steps; j++) {
        if (!(it.mask >> (j * 8 / steps | 0) & 1)) continue;
        const p = (j + .5) / steps * 2 * Math.PI, c = Math.cos(p), y = it.mux === 0 ? Math.sin(p) : it.mux === 1 ? -c : it.mux === 2 ? c : 0;
        const u = M / 2 + (cx - c * it.ax) * S - .5, v = N / 2 - (cy + y * it.ay) * S - .5, a = Math.floor(u), q = Math.floor(v), fu = u - a, fv = v - q;
        if (a < 0 || q < 0 || a > M - 2 || q > N - 2) continue;
        const o = q * M + a;
        A[o] += e * (1 - fu) * (1 - fv); A[o + 1] += e * fu * (1 - fv); A[o + M] += e * (1 - fu) * fv; A[o + M + 1] += e * fu * fv;
      }
    }
  };
  const blur = (from, to, w, h) => {      // along the rows, turned: twice is both ways
    to.fill(0);
    for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
      const v = from[y * w + x];
      if (v) for (let k = Math.max(-R, -x), e = Math.min(R, w - 1 - x); k <= e; k++) to[(x + k) * h + y] += v * kernel[k + R];
    }
  };
  parentPort.on('message', i => {
    A.fill(0);
    light(list(i), 1);
    const lit = counted;
    if (i) light(list(i - 1), 0.12);        // the phosphor's afterglow
    blur(A, B, M, N); blur(B, A, N, M);
    const f = Buffer.alloc(M * N * 3), ref = 0.09;
    for (let q = 0; q < M * N; q++) {
      const px = Math.abs(q % M + .5 - M / 2) / S, py = Math.abs((q / M | 0) + .5 - N / 2) / S, rr = WIDE ? 1.31 * Math.max(px / 1.325, py / 1.06) : Math.hypot(px, py), l = 1 - Math.exp(-A[q] / ref), bg = rr > 1.3 && rr < 1.32 ? 60 : rr > 1.3 ? 14 : 5;
      f[3 * q] = Math.min(255, bg + 150 * l * l); f[3 * q + 1] = Math.min(255, bg + 250 * l); f[3 * q + 2] = Math.min(255, bg + 165 * l * l);
    }
    parentPort.postMessage({ i, f, lit });
  });
}
