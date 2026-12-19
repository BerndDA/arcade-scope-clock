#!/usr/bin/env node
// Plays a video on the clock's VIDEO scene: ffmpeg decodes it in real time, each frame is sampled on
// the rings (512 steps each) and dithered to lit and dark steps, then sent over Wi-Fi (UDP; the
// format: src/scenes/video.h). The clock is found by a broadcast. Node and ffmpeg only.
//
//   node tools/play.js <video | ard | zdf | life | test | grid> [options]
//     video: a file or a stream's URL; ard, zdf: their live streams
//     life: Conway's game of life, test: ffmpeg's test card, grid: lines, to set --phase
//   --lines       the beam runs to and fro in lines, from top to bottom, instead of rings: a square
//                 picture. Each of --rings' orbits gives two lines
//   --wide        with --lines: the whole 16:9 picture
//   --phase D     the beam ahead of its steps by D degrees of the orbit (default -1.2: the
//                 owner's board and HM 412, with the clock's PHASE at 53). Wrong, lines show
//                 a double image (rings: a turned picture). The left and right arrow keys change it
//                 while it plays
//   --rings N     rings per frame (default 256, the most): more is finer, and a field takes
//                 N x 32 us (128: 4 ms, 256: 8 ms), so it flickers more
//   --steps N     steps per ring: 512 (62.5 ns each, default) or 256
//   --r R         the outer ring, picture units (default 0.95: ±2.4 V, a scope; 1.3 on the tube)
//   --tube        the DG7-74A's gains (0.679, 0.697) and r 1.25
//   --bw          black and white (threshold) instead of dithered grey
//   --gamma G     the picture's gamma (default 1.6: the phosphor's light is about linear in beam time)
//   --invert      dark lit
//   --fps F       frame rate (default 50: at 25 a video's frames come twice, with the dots in new places)
//   --loop        play the video over and over
//   --mac         the video on the Mac too, in a window (ffplay); the scope follows its
//                 clock. q in the window or closing it stops both
//   --no-sound    the sound not on the clock (by default it plays on its SID, the SIDKick's DAC:
//                 8 bits, 44.1 kHz, in step with the picture) but in --mac's window
//   --ip A        the clock's address, if the broadcast doesn't find it
//   --preview F   no clock: the frame at --at seconds (default 1) as the phosphor would show it, to
//                 F (.pgm), and the source frame beside it
//
// The encoding (rings, brightness, dithering) is simulator/js/ringvideo.js, shared with
// simulator/video.html, which shows the same on the Mac without the clock.

const fs = require('fs');
const { spawn } = require('child_process');

const args = process.argv.slice(2);
const opt = (name, def) => { const i = args.indexOf(name); return i >= 0 ? args[i + 1] : def; };
const flag = name => args.includes(name);
const src = args.find((a, i) => !a.startsWith('--') && !(i > 0 && ['--rings', '--steps', '--r', '--gamma', '--fps', '--phase', '--ip', '--preview', '--at'].includes(args[i - 1])));
const PREVIEW = opt('--preview', null), AT = parseFloat(opt('--at', '1'));
if (!src) { console.error('usage: play.js <video | ard | zdf | life | test | grid> [--lines [--wide]] [--phase D] [--rings N] [--r R] [--tube] [--bw] [--gamma G] [--invert] [--fps F] [--loop] [--mac] [--no-sound] [--ip A]'); process.exit(1); }

const STEPS = opt('--steps', '512') === '256' ? 256 : 512;
const LINES = flag('--lines'), WIDE = LINES && flag('--wide');
const PY = 512, PX = WIDE ? 910 : PY;
let phase = parseFloat(opt('--phase', '-1.2'));
const RINGS = Math.max(1, Math.min(256, parseInt(opt('--rings', '256'), 10)));
const TUBE = flag('--tube');
const R = parseFloat(opt('--r', TUBE ? '1.25' : '0.95'));
const GX = TUBE ? 0.679 : 1, GY = TUBE ? 0.697 : 1;
const GAMMA = parseFloat(opt('--gamma', '1.6')), FPS = parseFloat(opt('--fps', '50'));
const BW = flag('--bw'), INVERT = flag('--invert'), MAC = flag('--mac') && !PREVIEW;
// The sound to the clock (not for ffmpeg's own pictures, which have none)
const SOUND = !flag('--no-sound') && !PREVIEW && !['life', 'test', 'grid'].includes(src);
const AHZ = 44100, ACHUNK = 1024;   // samples a packet: 23 ms
const LIVE = {
  ard: 'https://daserste-live.ard-mcdn.de/daserste/live/hls/de/master.m3u8',
  zdf: 'https://zdf-hls-15.akamaized.net/hls/live/2016498/de/veryhigh/master.m3u8',
};

// ---------------------------------------------------------------- Wi-Fi (src/scenes/video.h)
const UDP_PORT = 5004, UDP_AHEAD = 0.15;  // seconds: the clock's buffer, VIDEO_DELAY_MS
let sock = null, pico = null, frameNo = 0, tries = 0, told = false;
if (!PREVIEW) {
  sock = require('dgram').createSocket('udp4');
  sock.on('message', (m, from) => {
    const t = m.toString();
    if (t.startsWith('SVU-')) {   // the clock, with another scene open
      tries = 0;
      if (!pico && !told) console.log(`play: the clock is at ${from.address}, in another scene: it switches to VIDEO by itself (once its menu is closed)`);
      told = true;
      return;
    }
    if (!t.startsWith('SVU!')) { if (from.address === pico) console.log(`clock: ${t}`); return; }
    if (!pico) console.log(`play: the clock is at ${from.address}`);
    pico = pico || from.address;
  });
  sock.on('error', e => console.error(`udp: ${e.message}`));
  const bcast = opt('--ip', null) ? [opt('--ip', null)] : Object.values(require('os').networkInterfaces()).flat()
    .filter(i => i.family === 'IPv4' && !i.internal)
    .map(i => { const m = i.netmask.split('.'); return i.address.split('.').map((b, k) => (+b | ~m[k]) & 255).join('.'); });
  const ask = () => {
    if (pico) return;
    if (++tries === 20) console.log('play: no answer yet, still asking. Is the clock on, and in the same network? Its VIDEO scene shows its address (--ip)');
    for (const a of bcast) sock.send('SVU?', UDP_PORT, a, () => {});
    setTimeout(ask, 500);
  };
  sock.bind(0, () => { sock.setBroadcast(true); ask(); });
}
// A frame (encode(): header and rings) in UDP packets of whole rings; t: its time in the video,
// show: when the clock shows it (ms, our clock)
let shown = null;   // the last frame's time in the video and when the clock shows it: the sound's too
function sendUdp(data, show, t) {
  if (!pico || stopping) return;
  const rb = STEPS / 8, per = Math.floor((1472 - 36) / rb), h = Buffer.alloc(36);
  show = Math.round(show);
  shown = { t, show };
  h.write('SVU1', 0, 'latin1');
  h.writeUInt32LE(frameNo++, 4);
  h.writeUInt32LE(show % 4294967296, 8);
  h.writeUInt16LE(RINGS, 12);
  h.writeUInt16LE(STEPS, 14);
  h.writeUInt16LE(LINES ? 1 : 0, 20);
  data.copy(h, 24, 8, 20);
  for (let i = 0; i < RINGS; i += per) {
    const n = Math.min(per, RINGS - i), p = Buffer.allocUnsafe(36 + n * rb);
    h.writeUInt16LE(i, 16);
    h.writeUInt16LE(n, 18);
    h.copy(p);
    data.copy(p, 36, HEAD + i * rb, HEAD + (i + n) * rb);
    sock.send(p, UDP_PORT, pico, () => {});
  }
}

// ---------------------------------------------------------------- the video
const input = src === 'life' ? ['-f', 'lavfi', '-i', `life=s=96x96:mold=10:r=25:ratio=0.1:death_color=black:life_color=white`]
  : src === 'test' ? ['-f', 'lavfi', '-i', `testsrc2=s=${PX}x${PY}:r=${FPS}`]
  : src === 'grid' ? ['-f', 'lavfi', '-i', `color=black:s=${PX}x${PY}:r=${FPS},format=gray,drawgrid=x=-4:y=-4:w=${(PX - 8) / 8 | 0}:h=${(PY - 8) / 8 | 0}:t=8:c=white`]
  : [...(flag('--loop') ? ['-stream_loop', '-1'] : []), '-i', LIVE[src] || src];
const CROP = WIDE ? `crop='min(iw,ih*16/9)':'min(ih,iw*9/16)'` : `crop='min(iw,ih)':'min(iw,ih)'`;
const TS0 = 10;
const ff = spawn('ffmpeg', ['-loglevel', 'error', ...(PREVIEW ? [] : ['-re']), ...(MAC ? ['-readrate_initial_burst', '8'] : []), ...input, ...(PREVIEW ? ['-ss', String(AT), '-frames:v', '1'] : []),
  '-map', '0:v:0', '-vf', `fps=${FPS}${MAC ? ':start_time=0' : ''},${CROP},scale=${PX}:${PY}:flags=area,format=gray`, '-f', 'rawvideo', '-',
  ...(MAC ? [...(LIVE[src] || !['life', 'test', 'grid'].includes(src) ? ['-c', 'copy'] : ['-c:v', 'mpeg2video', '-q:v', '3']), '-sn', '-dn', '-output_ts_offset', String(TS0), '-muxdelay', '0', '-muxpreload', '0', '-f', 'mpegts', 'pipe:3'] : []),
  ...(SOUND ? ['-map', '0:a:0', '-vn', '-ac', '1', '-ar', String(AHZ), '-f', 'u8', 'pipe:4'] : [])],
  { stdio: ['ignore', 'pipe', 'inherit', MAC ? 'pipe' : 'ignore', ...(SOUND ? ['pipe'] : [])] });

// The sound: unsigned 8 bits, mono, in packets of ACHUNK samples by their time in the video; each
// goes with the frames, timed from the last one sent (src/scenes/video.h: "SVA1")
let abuf = Buffer.alloc(0), apos = 0;
const aqueue = [];
if (SOUND) ff.stdio[4].on('data', d => {
  abuf = Buffer.concat([abuf, d]);
  for (; abuf.length >= ACHUNK; abuf = abuf.subarray(ACHUNK), apos += ACHUNK)
    aqueue.push({ t: apos / AHZ, pos: apos, data: Buffer.from(abuf.subarray(0, ACHUNK)) });
});
function sendSound(upTo) {
  while (aqueue.length && aqueue[0].t <= upTo) {
    const a = aqueue.shift();
    if (!pico || stopping || !shown) continue;
    const p = Buffer.alloc(20 + a.data.length);
    p.write('SVA1', 0, 'latin1');
    p.writeUInt32LE(a.pos % 4294967296, 4);
    p.writeUInt32LE(Math.round(shown.show + (a.t - shown.t) * 1000) % 4294967296, 8);
    p.writeUInt16LE(a.data.length, 12);
    p.writeUInt32LE(AHZ, 16);
    a.data.copy(p, 20);
    sock.send(p, UDP_PORT, pico, () => {});
  }
}

// --mac: the same download goes to ffplay. Its status line gives the time it is showing; the
// frames for the scope wait in a queue until then. TS0 keeps the copy's timestamps positive.
let mac = null, clock = NaN, clockAt = 0;
const queue = [];
if (MAC) {
  mac = spawn('ffplay', ['-loglevel', 'error', '-stats', '-autoexit', ...(SOUND ? ['-an'] : []), '-window_title', `${src} (Scope Clock)`, '-x', '960', '-y', '540', '-i', '-'], { stdio: ['pipe', 'ignore', 'pipe'] });
  ff.stdio[3].pipe(mac.stdin);
  mac.stdin.on('error', () => {});
  mac.stderr.on('data', d => {
    const m = [...d.toString().matchAll(/(-?[\d.]+) +(?:A-V|M-V|M-A):/g)].pop();
    if (!m) { if (!/nan|A-V|M-V|M-A/.test(d)) process.stderr.write(d); return; }
    const t = parseFloat(m[1]) - TS0;
    if (t !== clock) { clock = t; clockAt = Date.now(); }
  });
  mac.on('exit', () => { console.log('play: window closed'); stop(); });
  mac.on('error', e => { console.error(`ffplay: ${e.message}`); ff.kill(); process.exit(1); });
  setInterval(() => {
    const age = (Date.now() - clockAt) / 1000;
    if (!(age < 0.5)) return;   // not started, or paused
    let p = null;
    const at = clock + age + UDP_AHEAD;   // the frame to send now
    while (queue.length && queue[0].t <= at) { if (p) skipped++; p = queue.shift(); }
    if (p) { late = at - p.t; send(encode(p.img), p.t); }
  }, 5);
}

const { makeEncoder, LINE_E } = require('../../../simulator/js/ringvideo.js');
const enc = makeEncoder({ rings: RINGS, steps: STEPS, px: PX, py: PY, lines: LINES, phase, gamma: GAMMA, bw: BW, invert: INVERT });
const FRAME = PX * PY, HEAD = 20;
const pkt = Buffer.alloc(HEAD + RINGS * STEPS / 8);
pkt.write(LINES ? 'SCL1' : 'SCV1', 0, 'latin1');
pkt.writeUInt16LE(RINGS, 4);
pkt.writeUInt16LE(STEPS, 6);
if (LINES) {   // half width, half height, an ellipse's half height
  const h = (WIDE ? R * 9 / 16 : R) * GY;
  pkt.writeFloatLE(R * GX, 8);
  pkt.writeFloatLE(h, 12);
  pkt.writeFloatLE(2 * LINE_E / RINGS * h, 16);
} else {
  pkt.writeFloatLE(R, 8);
  pkt.writeFloatLE(GX, 12);
  pkt.writeFloatLE(GY, 16);
}
function encode(img) {
  pkt.set(enc.encode(img), HEAD);
  return pkt;
}

// The phosphor's view of a frame: a lit step glows by beam time per length, R / r; a blur over
// about two rings for the spot and the eye. Beside it the source frame.
function preview(img, file) {
  const W = 512, out = new Float32Array(W * W), B = Math.max(2, Math.round(W / RINGS));
  if (LINES) {   // where each lit step runs, in eight pieces
    const a = W * W / RINGS / STEPS / 8;
    for (let i = 0; i < RINGS; i++) for (let j = 0; j < STEPS * 8; j++) {
      const k = j >> 3, phi = (j + 0.5) / STEPS / 8 * 2 * Math.PI;
      if (!(pkt[HEAD + i * STEPS / 8 + (k >> 3)] >> (k & 7) & 1)) continue;
      const x = (1 - Math.cos(phi)) / 2 * W, y = (i + 0.5 - LINE_E * Math.sin(phi)) / RINGS * W;
      out[Math.max(0, Math.min(W - 1, y | 0)) * W + Math.min(W - 1, x | 0)] += a * Math.PI / 2;
    }
  } else for (let y = 0; y < W; y++) for (let x = 0; x < W; x++) {
    const u = (x + 0.5) / W * 2 - 1, v = 1 - (y + 0.5) / W * 2, rho = Math.hypot(u, v);
    if (rho >= 1) continue;
    const i = Math.min(RINGS - 1, Math.floor(rho * RINGS));
    let phi = Math.atan2(v, -u); if (phi < 0) phi += 2 * Math.PI;   // the beam at (-r cos, r sin)
    const k = Math.floor(phi / (2 * Math.PI) * STEPS) % STEPS;
    const lit = pkt[HEAD + i * STEPS / 8 + (k >> 3)] >> (k & 7) & 1;
    out[y * W + x] = lit * RINGS / (i + 0.5);
  }
  const pgm = Buffer.alloc(2 * W * W);
  for (let y = 0; y < W; y++) for (let x = 0; x < W; x++) {
    let s = 0, n = 0;
    for (let dy = -B; dy <= B; dy++) for (let dx = -B; dx <= B; dx++) {
      const yy = y + dy, xx = x + dx;
      if (yy >= 0 && xx >= 0 && yy < W && xx < W) { s += out[yy * W + xx]; n++; }
    }
    pgm[y * 2 * W + x] = Math.min(255, Math.round(Math.pow(s / n, 1 / GAMMA) * 255));
    const sx = Math.floor(x / W * PX), sy = Math.floor(y / W * PY);
    pgm[y * 2 * W + W + x] = img[sy * PX + sx];
  }
  fs.writeFileSync(file, Buffer.concat([Buffer.from(`P5 ${2 * W} ${W} 255\n`), pgm]));
  console.log(`preview: ${file}`);
}

// When the clock shows a frame. With --mac: as the window does. Else by its time in the video, from
// the first frame on: ffmpeg hands over its frames in bursts when it writes the sound too, and frames
// timed as they come would be due together. Over 100 ms late: from there on anew
let base = null;
function showAt(t) {
  const now = Date.now();
  if (MAC) return now + (UDP_AHEAD - late) * 1000;
  if (base === null || base + t * 1000 < now + UDP_AHEAD * 1000 - 100) base = now + UDP_AHEAD * 1000 - t * 1000;
  return base + t * 1000;
}
let buf = Buffer.alloc(0), sent = 0, got = 0, skipped = 0, late = 0, t0 = 0;
function send(data, t) {
  if (!t0) t0 = Date.now();
  sendUdp(data, showAt(t), t);
  sendSound(t + 0.1);   // the sound a little ahead: the clock's ring holds 370 ms
  if (++sent % (FPS * 5) === 0) console.log(`play: ${sent} frames, ${(sent / ((Date.now() - t0) / 1000)).toFixed(1)} fps`
    + (MAC ? `, ${Math.round(late * 1000)} ms behind the window, ${skipped} skipped, ${(queue.length / FPS).toFixed(1)} s buffered` : ''));
}
ff.stdout.on('data', chunk => {
  buf = Buffer.concat([buf, chunk]);
  while (buf.length >= FRAME) {
    const img = buf.subarray(0, FRAME);
    if (PREVIEW) { encode(img); preview(img, PREVIEW); process.exit(0); }
    if (MAC) queue.push({ t: got++ / FPS, img: Buffer.from(img) }); else send(encode(img), got++ / FPS);
    buf = buf.subarray(FRAME);
  }
});
ff.on('exit', code => { console.log(`play: ffmpeg ended (${code}), ${sent} frames`); if (!MAC) setTimeout(stop, 300); });
let stopping = false;
function stop() {
  if (stopping) return;
  stopping = true;
  ff.kill();
  if (mac) mac.kill();
  if (!pico) process.exit(0);
  // The end of the stream, so the clock goes on at once; three times, as any packet may get lost
  for (let i = 0; i < 3; i++) setTimeout(() => sock.send('SVU.', UDP_PORT, pico, () => {}), 30 * i);
  setTimeout(() => process.exit(0), 120);
}
for (const s of ['SIGINT', 'SIGTERM']) process.on(s, stop);
// The arrow keys: the phase, 0.2 degrees a press
if (!PREVIEW && process.stdin.isTTY) {
  process.stdin.setRawMode(true);
  process.stdin.on('data', d => {
    for (const c of d.toString().match(/\x1b\[[A-D]|[\s\S]/g)) {
      if (c === '\x03' || c === 'q') { process.stdin.setRawMode(false); stop(); }
      if (c !== '\x1b[C' && c !== '\x1b[D') continue;
      phase = Math.round((phase + (c === '\x1b[C' ? 0.2 : -0.2)) * 10) / 10;
      enc.setPhase(phase);
      console.log(`play: --phase ${phase}`);
    }
  });
}
if (!PREVIEW) console.log(`play: ${src} to ${opt('--ip', 'Wi-Fi')}, ${LINES ? `${2 * RINGS} lines` : `${RINGS} rings`} x ${LINES ? STEPS / 2 : STEPS} steps, r ${R}${TUBE ? ' (tube)' : ''}, ${BW ? 'black and white' : 'dithered'}; ${process.stdin.isTTY ? 'left/right: --phase, ' : ''}Ctrl+C stops`);
