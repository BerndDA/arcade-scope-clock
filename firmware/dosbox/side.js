// A recorded game of GTA 1 and the clock's picture of it, side by side: DOSBox's video of the game (make gta
// RECORD=1: build/gta/capture/videoNNNN.avi) and the shapes it sent the clock meanwhile (scope-<time>.bin), drawn
// as the tube shows them by the firmware's own picture code (simulator/tools/orbit-game/orbits.js).
//   node side.js [video.avi] [scope.bin] [--seconds=S]   the newest of each by default; to build/gta/capture/side.mp4
//   ... --zoom=Z                                         the city drawn again from a camera Z times as high (Z = 2: twice as
//                                                        wide), the game's screen a dim box in it; to side-zoomZ.mp4
const fs = require('fs'), path = require('path'), { spawn, execFileSync } = require('child_process');
const { orbits, phosphor, TUBE } = require('../../simulator/tools/orbit-game/orbits');

const DIR = path.join(__dirname, '..', '..', 'build', 'gta', 'capture');
const args = process.argv.slice(2), opt = (k, d) => { const a = args.find(s => s.startsWith(`--${k}=`)); return a ? +a.split('=')[1] : d; };
const newest = ext => {
  const all = fs.existsSync(DIR) ? fs.readdirSync(DIR).filter(f => f.toLowerCase().endsWith(ext)).map(f => path.join(DIR, f)) : [];
  return all.sort((a, b) => fs.statSync(b).mtimeMs - fs.statSync(a).mtimeMs)[0];
};
const video = args.find(a => /\.avi$/i.test(a)) || newest('.avi'), shapes = args.find(a => /\.bin$/i.test(a)) || newest('.bin');
if (!video || !shapes) { console.error(`side: no recording in ${DIR} (make gta RECORD=1)`); process.exit(1); }

// The recording (gta.cpp in DOSBox's src/scopeclock): "GTR2", u8 length and the map's name; then a frame each: u32
// emulated ms since the video began, u16 beam time per length (1/16), u16 shapes, float the view's centre x, y,
// width, height (blocks), u16 things, u16 0, 40 bytes a thing (float x 4, y 4, h, u8 kind, 0 x 3), then 20 bytes a
// shape: u8 kind, mask, part, 0, float x 4. Older recordings have neither the head nor the view and things
const b = fs.readFileSync(shapes), frames = [], v2 = b.toString('latin1', 0, 4) === 'GTR2';
const mapName = v2 ? b.toString('latin1', 5, 5 + b[4]) : null;
const shape = o => ({ t: b[o] ? 'e' : 'l', mask: b[o + 1], part: b[o + 2], v: [0, 1, 2, 3].map(k => b.readFloatLE(o + 4 + 4 * k)) });
for (let p = v2 ? 5 + b[4] : 0; p + 8 <= b.length;) {
  const ms = b.readUInt32LE(p), bright = b.readUInt16LE(p + 4), n = b.readUInt16LE(p + 6); p += 8;
  let view = null, things = [];
  if (v2) {
    if (p + 20 > b.length) break;
    const nt = b.readUInt16LE(p + 16);
    view = [0, 1, 2, 3].map(k => b.readFloatLE(p + 4 * k)); p += 20;
    if (p + 40 * nt > b.length) break;
    things = Array.from({ length: nt }, (_, i) => [...Array(9).keys()].map(k => b.readFloatLE(p + 40 * i + 4 * k)).concat(b[p + 40 * i + 36])); p += 40 * nt;
  }
  if (p + 20 * n > b.length) break;
  frames.push({ ms, bright, view, things, s: Array.from({ length: n }, (_, i) => shape(p + 20 * i)) }); p += 20 * n;
}
const ZOOM = opt('zoom', 0);
if (ZOOM && !v2) { console.error('side: --zoom needs a recording with the views (make gta RECORD=1 with the DOSBox of now)'); process.exit(1); }
if (ZOOM) redraw();

// The city again from a camera ZOOM times as high, as gta.cpp's to_camera() but wider, by gtacity.c on the Mac
// (simulator/tools/gta-city/gtacity_host.c), with the game's screen as a dim box. Like flyover.js, less beam time
// where a frame would take longer than 1/25 s
function redraw() {
  const CITY = path.join(__dirname, '..', '..', 'simulator', 'tools', 'gta-city'), DATA = path.join(DIR, '..', 'cd', 'GTADATA');
  const HOST = path.join(DIR, '..', 'still', 'gtacity_host'), cmp = path.join(DATA, mapName);
  fs.mkdirSync(path.dirname(HOST), { recursive: true });
  execFileSync('cc', ['-std=c99', '-O2', '-Wall', '-Wextra', '-Wdouble-promotion', path.join(CITY, 'gtacity_host.c'), path.join(CITY, 'gtacity.c'), '-lm', '-o', HOST]);
  const style = path.join(DATA, `STYLE00${fs.readFileSync(cmp)[4]}.GRY`);
  const GAME = 2 * 480 / 2 / 1.36, TARGET = Math.floor(31250 / 25) - 25;
  const input = frames.map(f => {
    const [x, y, w, h] = f.view, scale = TUBE / (Math.hypot(w, h) / 2) / ZOOM;
    return `${x} ${y} ${GAME * w * ZOOM / 640} ${scale} 0 31 ${f.ms / 1000} ${f.things.map(t => t.join(' ')).join(' ')}\n`;
  }).join('');
  const o = execFileSync(HOST, [cmp, style], { input, maxBuffer: 1 << 30 });
  let p = 0, dimmed = 0, most = 0;
  for (const f of frames) {
    const n = o.readInt32LE(p); p += 8;
    const s = Array.from({ length: n }, () => { const r = { t: o[p] ? 'e' : 'l', mask: o[p + 1], part: o[p + 2], v: [0, 1, 2, 3].map(i => o.readFloatLE(p + 4 + 4 * i)) }; p += 20; return r; });
    const [, , w, h] = f.view, scale = TUBE / (Math.hypot(w, h) / 2) / ZOOM, bx = w / 2 * scale, by = h / 2 * scale;
    for (const [x0, y0, x1, y1] of [[-bx, -by, bx, -by], [bx, -by, bx, by], [bx, by, -bx, by], [-bx, by, -bx, -by]])
      s.push({ t: 'l', mask: 0, part: 3, v: [x0, y0, x1, y1] });
    let bright = 48, r = orbits(s, TUBE, bright / 16);
    for (let k = 0; k < 4 && r.lit + r.dark > TARGET; k++) { bright = Math.max(8, Math.floor(bright * TARGET / (r.lit + r.dark))); r = orbits(s, TUBE, bright / 16); }
    if (bright < 48) dimmed++;
    most = Math.max(most, r.lit + r.dark);
    f.s = s; f.bright = bright;
  }
  console.log(`side: drawn again ${ZOOM} times as wide; ${dimmed} of ${frames.length} frames with less beam time for 25 Hz, the most orbits ${most}`);
}
console.log(`side: ${path.basename(video)} and ${path.basename(shapes)}: ${frames.length} frames of shapes, ${(frames.length ? frames[frames.length - 1].ms / 1000 : 0).toFixed(1)} s`);

// The game at 4:3 (its 320 x 200 or 640 x 480 as the monitor shows it), the tube square beside it, 25 frames a second
const FPS = 25, N = 720, GW = 960, W = GW + N, secs = opt('seconds', 0), file = path.join(DIR, ZOOM ? `side-zoom${ZOOM}.mp4` : 'side.mp4');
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
