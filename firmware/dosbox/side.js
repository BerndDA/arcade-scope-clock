// A recorded session of GTA 1 and the clock's picture of it, side by side: DOSBox's video (make gta RECORD=1:
// build/gta/capture/videoNNNN.avi, a new one at each change of the screen mode) and what it sent the clock meanwhile
// (scope-<time>.bin): the city as shapes, drawn as the tube shows them by the firmware's own picture code
// (simulator/tools/orbit-game/orbits.js), and the menus as pictures in lines.
//   node side.js [scope.bin] [--seconds=S]   the newest by default, with the videos made while it was; to build/gta/capture/side-<its time>.mp4
//   node side.js video.avi scope.bin         one video (recordings of a game only, from before the menus were in them)
//   ... --zoom=Z                             the city drawn again from a camera Z times as high (Z = 2: twice as
//                                            wide), the game's screen a dim box in it; to side-<its time>-zoomZ.mp4
const fs = require('fs'), path = require('path'), { spawn, execFileSync } = require('child_process');
const { orbits, phosphor, TUBE, GX, GY } = require('../../simulator/tools/orbit-game/orbits');

const DIR = path.join(__dirname, '..', '..', 'build', 'gta', 'capture');
const args = process.argv.slice(2), opt = (k, d) => { const a = args.find(s => s.startsWith(`--${k}=`)); return a ? +a.split('=')[1] : d; };
const all = ext => fs.existsSync(DIR) ? fs.readdirSync(DIR).filter(f => f.toLowerCase().endsWith(ext)).map(f => path.join(DIR, f)) : [];
const shapes = args.find(a => /\.bin$/i.test(a)) || all('.bin').sort((a, b) => fs.statSync(b).mtimeMs - fs.statSync(a).mtimeMs)[0];
if (!shapes) { console.error(`side: no recording in ${DIR} (make gta RECORD=1)`); process.exit(1); }
// The videos DOSBox made while the recording was being written, in order
const rec = fs.statSync(shapes);
const videos = args.filter(a => /\.avi$/i.test(a)).length ? args.filter(a => /\.avi$/i.test(a))
  : all('.avi').filter(f => { const t = fs.statSync(f).birthtimeMs; return t >= rec.birthtimeMs - 5000 && t <= rec.mtimeMs; }).sort();
if (!videos.length) { console.error(`side: no video made while ${path.basename(shapes)} was`); process.exit(1); }

// The recording (gta.cpp in DOSBox's src/scopeclock): "GTR3", then a frame each: u32 emulated ms since the video
// began, u16 what it is, u16 n. The city: the u16 is the beam time per length (1/16), n shapes; float the view's
// centre x, y, width, height (blocks), u16 things, u16 0, 40 bytes a thing (float x 4, y 4, h, u8 kind, 0 x 3), then
// 20 bytes a shape: u8 kind, mask, part, 0, float x 4. 0xfffe: the map from here on, its name n bytes. 0xffff: a
// picture in lines, n orbits; float a, b, c, then 64 bytes an orbit. "GTR2": the map's name (u8 length) in the head,
// only cities; older ones only the shapes
const b = fs.readFileSync(shapes), frames = [], magic = b.toString('latin1', 0, 4);
const v3 = magic === 'GTR3', v2 = magic === 'GTR2' || v3;
let mapName = magic === 'GTR2' ? b.toString('latin1', 5, 5 + b[4]) : 'NYC.CMP';
const shape = o => ({ t: b[o] ? 'e' : 'l', mask: b[o + 1], part: b[o + 2], v: [0, 1, 2, 3].map(k => b.readFloatLE(o + 4 + 4 * k)) });
for (let p = v3 ? 4 : magic === 'GTR2' ? 5 + b[4] : 0; p + 8 <= b.length;) {
  const ms = b.readUInt32LE(p), what = b.readUInt16LE(p + 4), n = b.readUInt16LE(p + 6); p += 8;
  if (v3 && what === 0xfffe) { if (p + n > b.length) break; mapName = b.toString('latin1', p, p + n); p += n; continue; }
  if (v3 && what === 0xffff) {
    if (p + 12 + 64 * n > b.length) break;
    frames.push({ ms, lines: { n, a: b.readFloatLE(p), b: b.readFloatLE(p + 4), c: b.readFloatLE(p + 8), bits: b.subarray(p + 12, p + 12 + 64 * n) } });
    p += 12 + 64 * n; continue;
  }
  let view = null, things = [];
  if (v2) {
    if (p + 20 > b.length) break;
    const nt = b.readUInt16LE(p + 16);
    view = [0, 1, 2, 3].map(k => b.readFloatLE(p + 4 * k)); p += 20;
    if (p + 40 * nt > b.length) break;
    things = Array.from({ length: nt }, (_, i) => [...Array(9).keys()].map(k => b.readFloatLE(p + 40 * i + 4 * k)).concat(b[p + 40 * i + 36])); p += 40 * nt;
  }
  if (p + 20 * n > b.length) break;
  frames.push({ ms, bright: what, view, things, map: mapName, s: Array.from({ length: n }, (_, i) => shape(p + 20 * i)) }); p += 20 * n;
}
frames.sort((x, y) => x.ms - y.ms);
const ZOOM = opt('zoom', 0);
if (ZOOM && !v2) { console.error('side: --zoom needs a recording with the views (make gta RECORD=1 with the DOSBox of now)'); process.exit(1); }
if (ZOOM) redraw();

// The city again from a camera ZOOM times as high, as gta.cpp's to_camera() but wider, by gtacity.c on the Mac
// (simulator/tools/gta-city/gtacity_host.c), with the game's screen as a dim box. Like flyover.js, less beam time
// where a frame would take longer than 1/25 s
function redraw() {
  const CITY = path.join(__dirname, '..', '..', 'simulator', 'tools', 'gta-city'), DATA = path.join(DIR, '..', 'cd', 'GTADATA');
  const HOST = path.join(DIR, '..', 'still', 'gtacity_host');
  fs.mkdirSync(path.dirname(HOST), { recursive: true });
  execFileSync('cc', ['-std=c99', '-O2', '-Wall', '-Wextra', '-Wdouble-promotion', path.join(CITY, 'gtacity_host.c'), path.join(CITY, 'gtacity.c'), '-lm', '-o', HOST]);
  const city = frames.filter(f => f.view);
  for (const name of new Set(city.map(f => f.map))) redrawOn(name, city.filter(f => f.map === name), DATA, HOST);
}
function redrawOn(mapName, frames, DATA, HOST) {
  const cmp = path.join(DATA, mapName), style = path.join(DATA, `STYLE00${fs.readFileSync(cmp)[4]}.GRY`);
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
  console.log(`side: ${mapName} drawn again ${ZOOM} times as wide; ${dimmed} of ${frames.length} frames with less beam time for 25 Hz, the most orbits ${most}`);
}
console.log(`side: ${videos.map(v => path.basename(v)).join(', ')} and ${path.basename(shapes)}: ${frames.filter(f => f.s).length} frames of the city, ${frames.filter(f => f.lines).length} pictures, ${(frames.length ? frames[frames.length - 1].ms / 1000 : 0).toFixed(1)} s`);

// A picture in lines as the clock draws it (firmware/controller/src/output/vfill.c): orbit i a flat ellipse at height
// b (1 - (2 i + 1) / n), half width a, half height c, in the outputs' units (the picture's are those over the
// gain); step k of 512 at (-cos phi, sin phi), phi = (k + 0.5) / 512 of a turn plus the phase the encoder made it
// for (picture.cpp, as VICE's: without it the way out and the way back fall apart, a ghost); each step a short
// stroke, as the beam moves while it is lit. The dots of the dithering change in every frame and the eye averages
// them: the last BLEND pictures together. The phosphor as orbits.js's
const LIT = 0.09, PHASE = -1.2 * Math.PI / 180, SUB = 4, BLEND = 3;
function linesPhosphor(pics, N, half = 1.36) {
  const A = new Float32Array(N * N), S = N / 2 / half, sig = 0.0065 * S, R = Math.ceil(3 * sig), e = LIT / SUB / pics.length;
  for (const { n, a, b: hb, c, bits } of pics) for (let i = 0; i < n; i++) {
    const y0 = hb * (1 - (2 * i + 1) / n);
    for (let k = 0; k < 512; k++) {
      if (!(bits[i * 64 + (k >> 3)] >> (k & 7) & 1)) continue;
      for (let j = 0; j < SUB; j++) {
        const phi = (k + (j + .5) / SUB) / 512 * 2 * Math.PI + PHASE, u = N / 2 - Math.cos(phi) * a / GX * S, v = N / 2 - (y0 + Math.sin(phi) * c) / GY * S;
        for (let y = Math.max(0, Math.floor(v) - R); y <= Math.min(N - 1, v + R); y++) for (let x = Math.max(0, Math.floor(u) - R); x <= Math.min(N - 1, u + R); x++)
          A[y * N + x] += e * Math.exp(-((x + .5 - u) ** 2 + (y + .5 - v) ** 2) / (2 * sig * sig));
      }
    }
  }
  const out = Buffer.alloc(N * N * 3);
  for (let p = 0; p < N * N; p++) {
    const x = (p % N + .5 - N / 2) / S, y = (N / 2 - (p / N | 0) - .5) / S, rr = Math.hypot(x, y), l = 1 - Math.exp(-A[p] / 0.09);
    const bg = rr > 1.3 && rr < 1.325 ? 60 : rr > 1.3 ? 18 : 6;
    out[3 * p] = Math.min(255, bg + 150 * l * l); out[3 * p + 1] = Math.min(255, bg + 250 * l); out[3 * p + 2] = Math.min(255, bg + 165 * l * l);
  }
  return out;
}
// Frame i: a picture blended with the ones just before it (while they are pictures too)
function picturesUpTo(i) {
  const out = [];
  for (let j = i; j >= 0 && out.length < BLEND && frames[j].lines; j--) out.unshift(frames[j].lines);
  return out;
}
const draw = i => frames[i].lines ? linesPhosphor(picturesUpTo(i), N) : phosphor(orbits(frames[i].s, TUBE, frames[i].bright / 16), N);

// The game at 4:3 (its 320 x 200 or 640 x 480 as the monitor shows it), the videos one after the other, the tube
// square beside it, 25 frames a second
const FPS = 25, N = 720, GW = 960, W = GW + N, secs = opt('seconds', 0), file = path.join(DIR, `side-${path.basename(shapes, '.bin').replace(/^scope-/, '')}${ZOOM ? `-zoom${ZOOM}` : ''}.mp4`);
const inputs = videos.flatMap(v => ['-i', v]);
const hasAudio = videos.every(v => execFileSync('ffprobe', ['-loglevel', 'error', '-select_streams', 'a', '-show_entries', 'stream=index', '-of', 'csv=p=0', v]).toString().trim() !== '');
const vgraph = videos.map((_, i) => `[${i}:v]fps=${FPS},scale=${GW}:${N}:flags=neighbor,setsar=1[v${i}]`).join(';') + ';' + videos.map((_, i) => `[v${i}]`).join('') + `concat=n=${videos.length}:v=1:a=0[v]`;
const agraph = videos.map((_, i) => `[${i + 1}:a]`).join('') + `concat=n=${videos.length}:v=0:a=1[a]`;
const dec = spawn('ffmpeg', ['-loglevel', 'error', ...inputs, '-filter_complex', vgraph, '-map', '[v]', ...(secs ? ['-t', String(secs)] : []), '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-'], { stdio: ['ignore', 'pipe', 'inherit'] });
const enc = spawn('ffmpeg', ['-loglevel', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', `${W}x${N}`, '-r', String(FPS), '-i', '-', ...inputs,
  ...(hasAudio ? ['-filter_complex', agraph, '-map', '0:v', '-map', '[a]', '-c:a', 'aac', '-b:a', '160k'] : ['-map', '0:v']), '-pix_fmt', 'yuv420p', '-crf', '18', '-shortest', file], { stdio: ['pipe', 'inherit', 'inherit'] });
const blank = phosphor(orbits([]), N);
let buf = Buffer.alloc(0), k = 0, at = -1, last = blank;
dec.stdout.on('data', chunk => {
  buf = Buffer.concat([buf, chunk]);
  while (buf.length >= GW * N * 3) {
    const g = buf.subarray(0, GW * N * 3), out = Buffer.alloc(W * N * 3), t = k++ * 1000 / FPS;
    let next = at;
    while (next + 1 < frames.length && frames[next + 1].ms <= t) next++;
    if (next !== at) { at = next; last = draw(at); }
    for (let y = 0; y < N; y++) { g.copy(out, y * W * 3, y * GW * 3, (y + 1) * GW * 3); last.copy(out, (y * W + GW) * 3, y * N * 3, (y + 1) * N * 3); }
    buf = buf.subarray(GW * N * 3);
    if (k % (FPS * 10) === 0) console.log(`side: ${k / FPS} s`);
    if (!enc.stdin.write(out)) { dec.stdout.pause(); enc.stdin.once('drain', () => dec.stdout.resume()); }
  }
});
dec.on('exit', () => { enc.stdin.end(); enc.on('exit', () => console.log(`${file}: ${k} frames, ${(fs.statSync(file).size / 1e6).toFixed(1)} MB`)); });
