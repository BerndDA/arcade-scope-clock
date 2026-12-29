// Jack in the Dark as strokes: a film, the game's own picture beside the clock's, with the game's sounds.
//   node film.js --keys=... [--from=1] [--to=3000] [--out=NAME]   keys as in jack_host.cpp; to build/jack/NAME.mp4 (film)
// 30 frames a second, every second tick of the game; with JACK_TICKS=4 15, as on the clock (the demo: JACK_DEMO=1). The parts are made side by side, each by a game of its own (it runs the
// same with the same keys). Engine and data: build/jack (make get).
const fs = require('fs'), path = require('path'), os = require('os'), { execFileSync, spawn } = require('child_process');
const { orbits, phosphor } = require('../orbit-game/orbits');
const { host, JACK, DATA } = require('./build');
const args = process.argv.slice(2), opt = (k, d) => { const a = args.find(s => s.startsWith(`--${k}=`)); return a ? a.slice(k.length + 3) : d; };
const FROM = +opt('from', 1), TO = +opt('to', 3000), KEYS = opt('keys', ''), TICKS = +process.env.JACK_TICKS || 1, STEP = TICKS > 1 ? 1 : 2, N = 720, W = 960, RATE = 11025, DIR = path.join(JACK, 'film');

function part(list, out) {                      // one part, in a process of its own
  const file = out + '.bin';
  execFileSync(process.env.JACK_HOST, [file, list.join(','), KEYS], { cwd: DATA, stdio: ['ignore', 'ignore', 'inherit'] });
  const fd = fs.openSync(file, 'r'), head = Buffer.alloc(16), pic = Buffer.alloc(640 * 400 * 4), img = Buffer.alloc((W + N) * N * 3);
  const enc = spawn('ffmpeg', ['-loglevel', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', `${W + N}x${N}`, '-r', String(60 / TICKS / STEP), '-i', '-', '-c:v', 'libx264', '-crf', '20', '-preset', 'fast', '-threads', '1', '-pix_fmt', 'yuv420p', out], { stdio: ['pipe', 'inherit', 'inherit'] });
  const counts = [];
  (async () => {
    while (fs.readSync(fd, head) === 16) {
      const n = head.readUInt32LE(4), b = Buffer.alloc(20 * n);
      fs.readSync(fd, b); fs.readSync(fd, pic);
      const s = Array.from({ length: n }, (_, k) => { const o = 20 * k; return { t: b[o] ? 'e' : 'l', mask: b[o + 1], part: b[o + 2], light: b[o + 3] / 16, v: [0, 1, 2, 3].map(j => b.readFloatLE(o + 4 + 4 * j)) }; });
      const r = orbits(s, 1.3, 3, true), ph = phosphor(r, N);
      counts.push(r.lit + r.dark);
      for (let y = 0; y < N; y++) {
        for (let x = 0; x < W; x++) { const o = 4 * ((y * 400 / N | 0) * 640 + (x * 640 / W | 0)), q = 3 * (y * (W + N) + x); img[q] = pic[o + 2]; img[q + 1] = pic[o + 1]; img[q + 2] = pic[o]; }
        ph.copy(img, (y * (W + N) + W) * 3, y * N * 3, (y + 1) * N * 3);
      }
      if (!enc.stdin.write(Buffer.from(img))) await new Promise(f => enc.stdin.once('drain', f));
    }
    enc.stdin.end();
    fs.closeSync(fd); fs.unlinkSync(file);
    enc.on('close', c => { fs.writeFileSync(out + '.json', JSON.stringify(counts)); process.exitCode = c; });
  })();
}

function sound(file, wav) {                     // the game's VOC files, each from its tick on
  const b = fs.readFileSync(file), n = Math.ceil((TO - FROM + 1) * TICKS / 60 * RATE), mix = new Float32Array(n), out = Buffer.alloc(44 + 2 * n);
  let made = 0;
  for (let p = 0; p + 8 <= b.length;) {
    const frame = b.readUInt32LE(p), size = b.readUInt32LE(p + 4), v = b.subarray(p + 8, p + 8 + size);
    p += 8 + size;
    if (frame < FROM || frame > TO || size < 34 || v[26] !== 1) continue;
    const len = Math.min(v.readUIntLE(27, 3) - 2, size - 32), step = 1e6 / (256 - v[30]) / RATE, at = Math.round((frame - FROM) * TICKS / 60 * RATE);
    for (let i = 0; i * step < len && at + i < n; i++) mix[at + i] += (v[32 + (i * step | 0)] - 128) / 128;
    made++;
  }
  out.write('RIFF', 0); out.writeUInt32LE(36 + 2 * n, 4); out.write('WAVEfmt ', 8); out.writeUInt32LE(16, 16); out.writeUInt16LE(1, 20); out.writeUInt16LE(1, 22);
  out.writeUInt32LE(RATE, 24); out.writeUInt32LE(2 * RATE, 28); out.writeUInt16LE(2, 32); out.writeUInt16LE(16, 34); out.write('data', 36); out.writeUInt32LE(2 * n, 40);
  mix.forEach((x, i) => out.writeInt16LE(Math.max(-32767, Math.min(32767, x * 20000 | 0)), 44 + 2 * i));
  fs.writeFileSync(wav, out);
  return made;
}

if (process.env.JACK_PART) part(...JSON.parse(process.env.JACK_PART)); else (async () => {
  const env = { ...process.env, JACK_HOST: process.env.JACK_HOST || host() }, K = os.cpus().length, all = [];
  fs.mkdirSync(DIR, { recursive: true });
  for (let f = FROM; f <= TO; f += STEP) all.push(f);
  const lists = Array.from({ length: K }, (_, i) => all.slice(i * all.length / K | 0, (i + 1) * all.length / K | 0)), files = lists.map((_, i) => path.join(DIR, `part-${i}.mp4`));
  const snd = path.join(DIR, 'sounds.bin'), wav = path.join(DIR, 'sounds.wav'), txt = path.join(DIR, 'parts.txt'), out = path.join(JACK, `${opt('out', 'film')}.mp4`);
  execFileSync(env.JACK_HOST, [snd + '.shapes', String(TO), KEYS], { cwd: DATA, env: { ...env, JACK_SOUNDS: snd }, stdio: ['ignore', 'ignore', 'inherit'] });
  const sounds = sound(snd, wav);
  const codes = await Promise.all(lists.map((l, i) => new Promise(f => spawn(process.execPath, [__filename, ...args], { env: { ...env, JACK_PART: JSON.stringify([l, files[i]]) }, stdio: 'inherit' }).on('close', f))));
  if (codes.some(c => c)) throw new Error('a part failed');
  fs.writeFileSync(txt, files.map(f => `file '${f}'\n`).join(''));
  execFileSync('ffmpeg', ['-loglevel', 'error', '-y', '-f', 'concat', '-safe', '0', '-i', txt, '-i', wav, '-c:v', 'copy', '-c:a', 'aac', '-b:a', '96k', '-movflags', '+faststart', out]);
  const c = files.flatMap(f => JSON.parse(fs.readFileSync(f + '.json'))).sort((a, b) => a - b);
  console.log(`${out}: ${c.length} frames, ${sounds} sounds; orbits: median ${c[c.length >> 1]}, 95 % ${c[c.length * .95 | 0]}, most ${c[c.length - 1]}; over 625 (50 Hz): ${c.filter(x => x > 625).length}`);
})();
