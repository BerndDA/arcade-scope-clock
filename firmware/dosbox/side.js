// A recorded game of GTA 1 and the clock's picture of it, side by side: DOSBox's video of the game (make gta
// RECORD=1: build/gta/capture/videoNNNN.avi) and the shapes it sent the clock meanwhile (scope-<time>.bin), drawn
// as the tube shows them by the firmware's own picture code (simulator/tools/orbit-game/orbits.js).
//   node side.js [video.avi] [scope.bin] [--seconds=S]   the newest of each by default; to build/gta/capture/side.mp4
const fs = require('fs'), path = require('path'), { spawn } = require('child_process');
const { orbits, phosphor, TUBE } = require('../../simulator/tools/orbit-game/orbits');

const DIR = path.join(__dirname, '..', '..', 'build', 'gta', 'capture');
const args = process.argv.slice(2), opt = (k, d) => { const a = args.find(s => s.startsWith(`--${k}=`)); return a ? +a.split('=')[1] : d; };
const newest = ext => {
  const all = fs.existsSync(DIR) ? fs.readdirSync(DIR).filter(f => f.toLowerCase().endsWith(ext)).map(f => path.join(DIR, f)) : [];
  return all.sort((a, b) => fs.statSync(b).mtimeMs - fs.statSync(a).mtimeMs)[0];
};
const video = args.find(a => /\.avi$/i.test(a)) || newest('.avi'), shapes = args.find(a => /\.bin$/i.test(a)) || newest('.bin');
if (!video || !shapes) { console.error(`side: no recording in ${DIR} (make gta RECORD=1)`); process.exit(1); }

// The shapes, a frame each: u32 emulated ms since the video began, u16 beam time per length (1/16), u16 shapes, then
// 20 bytes a shape: u8 kind, mask, part, 0, float x 4 (gta.cpp in DOSBox's src/scopeclock)
const b = fs.readFileSync(shapes), frames = [];
for (let p = 0; p + 8 <= b.length;) {
  const ms = b.readUInt32LE(p), bright = b.readUInt16LE(p + 4), n = b.readUInt16LE(p + 6); p += 8;
  if (p + 20 * n > b.length) break;
  const s = Array.from({ length: n }, (_, i) => { const o = p + 20 * i; return { t: b[o] ? 'e' : 'l', mask: b[o + 1], part: b[o + 2], v: [0, 1, 2, 3].map(k => b.readFloatLE(o + 4 + 4 * k)) }; });
  frames.push({ ms, bright, s }); p += 20 * n;
}
console.log(`side: ${path.basename(video)} and ${path.basename(shapes)}: ${frames.length} frames of shapes, ${(frames.length ? frames[frames.length - 1].ms / 1000 : 0).toFixed(1)} s`);

// The game at 4:3 (its 320 x 200 or 640 x 480 as the monitor shows it), the tube square beside it, 25 frames a second
const FPS = 25, N = 720, GW = 960, W = GW + N, secs = opt('seconds', 0), file = path.join(DIR, 'side.mp4');
const dec = spawn('ffmpeg', ['-loglevel', 'error', '-i', video, ...(secs ? ['-t', String(secs)] : []), '-vf', `fps=${FPS},scale=${GW}:${N}:flags=neighbor`, '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-'], { stdio: ['ignore', 'pipe', 'inherit'] });
const enc = spawn('ffmpeg', ['-loglevel', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', `${W}x${N}`, '-r', String(FPS), '-i', '-', '-i', video,
  '-map', '0:v', '-map', '1:a?', '-c:a', 'aac', '-b:a', '160k', '-pix_fmt', 'yuv420p', '-crf', '18', '-shortest', file], { stdio: ['pipe', 'inherit', 'inherit'] });
const blank = phosphor(orbits([]), N);
let buf = Buffer.alloc(0), k = 0, at = -1, last = blank;
dec.stdout.on('data', chunk => {
  buf = Buffer.concat([buf, chunk]);
  while (buf.length >= GW * N * 3) {
    const g = buf.subarray(0, GW * N * 3), out = Buffer.alloc(W * N * 3), t = k++ * 1000 / FPS;
    let next = at;
    while (next + 1 < frames.length && frames[next + 1].ms <= t) next++;
    if (next !== at) { at = next; last = phosphor(orbits(frames[at].s, TUBE, frames[at].bright / 16), N); }
    for (let y = 0; y < N; y++) { g.copy(out, y * W * 3, y * GW * 3, (y + 1) * GW * 3); last.copy(out, (y * W + GW) * 3, y * N * 3, (y + 1) * N * 3); }
    buf = buf.subarray(GW * N * 3);
    if (k % (FPS * 10) === 0) console.log(`side: ${k / FPS} s`);
    if (!enc.stdin.write(out)) { dec.stdout.pause(); enc.stdin.once('drain', () => dec.stdout.resume()); }
  }
});
dec.on('exit', () => { enc.stdin.end(); enc.on('exit', () => console.log(`${file}: ${k} frames, ${(fs.statSync(file).size / 1e6).toFixed(1)} MB`)); });
