#!/usr/bin/env node
// Plays a video on the scope: ffmpeg decodes it in real time, each frame is sampled on the rings
// (256 steps each) and dithered to lit and dark steps, then sent to the Pico (scope-video firmware)
// over USB. Node and ffmpeg only.
//
//   node tools/play.js <video | life | test> [options]
//     life: Conway's game of life, test: ffmpeg's test card (both from ffmpeg's generators)
//   --rings N     rings per frame (default 128; 256 at most): more is finer, and a field takes
//                 N x 32 us (128: 4 ms, 256: 8 ms), so it flickers more
//   --r R         the outer ring, picture units (default 0.95: ±2.4 V, a scope; 1.3 on the tube)
//   --tube        the DG7-74A's gains (0.679, 0.697) and r 1.25
//   --bw          black and white (threshold) instead of dithered grey
//   --gamma G     the picture's gamma (default 1.6: the phosphor's light is about linear in beam time)
//   --invert      dark lit
//   --fps F       frame rate (default 25)
//   --loop        play the video over and over
//   --port P      the Pico's port (default: the first /dev/cu.usbmodem*)
//   --preview F   no Pico: the frame at --at seconds (default 1) as the phosphor would show it, to
//                 F (.pgm), and the source frame beside it
//
// The encoding (rings, brightness, dithering) is simulator/js/ringvideo.js, shared with
// simulator/video.html, which shows the same on the Mac without the Pico.

const fs = require('fs');
const { spawn, spawnSync } = require('child_process');

const args = process.argv.slice(2);
const opt = (name, def) => { const i = args.indexOf(name); return i >= 0 ? args[i + 1] : def; };
const flag = name => args.includes(name);
const src = args.find((a, i) => !a.startsWith('--') && !(i > 0 && ['--rings', '--r', '--gamma', '--fps', '--port', '--preview', '--at'].includes(args[i - 1])));
const PREVIEW = opt('--preview', null), AT = parseFloat(opt('--at', '1'));
if (!src) { console.error('usage: play.js <video | life | test> [--rings N] [--r R] [--tube] [--bw] [--gamma G] [--invert] [--fps F] [--loop] [--port P]'); process.exit(1); }

const STEPS = 256, PX = 384;
const RINGS = Math.max(1, Math.min(256, parseInt(opt('--rings', '128'), 10)));
const TUBE = flag('--tube');
const R = parseFloat(opt('--r', TUBE ? '1.25' : '0.95'));
const GX = TUBE ? 0.679 : 1, GY = TUBE ? 0.697 : 1;
const GAMMA = parseFloat(opt('--gamma', '1.6')), FPS = parseFloat(opt('--fps', '25'));
const BW = flag('--bw'), INVERT = flag('--invert');

// ---------------------------------------------------------------- the port
let fd = -1, port = null;
if (!PREVIEW) {
port = opt('--port', null) || fs.readdirSync('/dev').filter(n => n.startsWith('cu.usbmodem')).sort().map(n => '/dev/' + n)[0];
if (!port) { console.error('no /dev/cu.usbmodem*: is the Pico connected (make flash)?'); process.exit(1); }
fd = fs.openSync(port, fs.constants.O_RDWR | fs.constants.O_NOCTTY);
spawnSync('stty', ['-f', port, 'raw', '-echo']);   // while it's open: no newline translation
// The Pico's status lines
const rd = fs.createReadStream(null, { fd, autoClose: false });
rd.on('data', d => process.stdout.write(d.toString().replace(/\r/g, '')));
rd.on('error', () => {});
}

// ---------------------------------------------------------------- the video
const input = src === 'life' ? ['-f', 'lavfi', '-i', `life=s=96x96:mold=10:r=${FPS}:ratio=0.1:death_color=black:life_color=white`]
  : src === 'test' ? ['-f', 'lavfi', '-i', `testsrc2=s=${PX}x${PX}:r=${FPS}`]
  : [...(flag('--loop') ? ['-stream_loop', '-1'] : []), '-i', src];
const ff = spawn('ffmpeg', ['-loglevel', 'error', ...(PREVIEW ? [] : ['-re']), ...input, ...(PREVIEW ? ['-ss', String(AT), '-frames:v', '1'] : []),
  '-vf', `fps=${FPS},crop='min(iw,ih)':'min(iw,ih)',scale=${PX}:${PX}:flags=area,format=gray`, '-f', 'rawvideo', '-'],
  { stdio: ['ignore', 'pipe', 'inherit'] });

const enc = require('../../../simulator/js/ringvideo.js').makeEncoder({ rings: RINGS, steps: STEPS, px: PX, gamma: GAMMA, bw: BW, invert: INVERT });
const FRAME = PX * PX, HEAD = 20;
const pkt = Buffer.alloc(HEAD + RINGS * STEPS / 8);
pkt.write('SCV1', 0, 'latin1');
pkt.writeUInt16LE(RINGS, 4);
pkt.writeUInt16LE(0, 6);
pkt.writeFloatLE(R, 8);
pkt.writeFloatLE(GX, 12);
pkt.writeFloatLE(GY, 16);
function encode(img) {
  pkt.set(enc.encode(img), HEAD);
  return pkt;
}

// The phosphor's view of a frame: a lit step glows by beam time per length, R / r; a blur over
// about two rings for the spot and the eye. Beside it the source frame.
function preview(img, file) {
  const W = 512, out = new Float32Array(W * W), B = Math.max(2, Math.round(W / RINGS));
  for (let y = 0; y < W; y++) for (let x = 0; x < W; x++) {
    const u = (x + 0.5) / W * 2 - 1, v = 1 - (y + 0.5) / W * 2, rho = Math.hypot(u, v);
    if (rho >= 1) continue;
    const i = Math.min(RINGS - 1, Math.floor(rho * RINGS));
    let phi = Math.atan2(v, -u); if (phi < 0) phi += 2 * Math.PI;   // the beam at (-r cos, r sin)
    const k = Math.floor(phi / (2 * Math.PI) * STEPS) % STEPS;
    const lit = pkt[HEAD + i * 32 + (k >> 3)] >> (k & 7) & 1;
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
    const sx = Math.floor(x / W * PX), sy = Math.floor(y / W * PX);
    pgm[y * 2 * W + W + x] = img[sy * PX + sx];
  }
  fs.writeFileSync(file, Buffer.concat([Buffer.from(`P5 ${2 * W} ${W} 255\n`), pgm]));
  console.log(`preview: ${file}`);
}

let buf = Buffer.alloc(0), sent = 0, t0 = Date.now();
ff.stdout.on('data', chunk => {
  buf = Buffer.concat([buf, chunk]);
  while (buf.length >= FRAME) {
    const img = buf.subarray(0, FRAME);
    if (PREVIEW) { encode(img); preview(img, PREVIEW); process.exit(0); }
    fs.writeSync(fd, encode(img));
    buf = buf.subarray(FRAME);
    if (++sent % (FPS * 5) === 0) console.log(`play: ${sent} frames, ${(sent / ((Date.now() - t0) / 1000)).toFixed(1)} fps`);
  }
});
ff.on('exit', code => { console.log(`play: ffmpeg ended (${code}), ${sent} frames`); setTimeout(() => process.exit(0), 300); });
process.on('SIGINT', () => { ff.kill(); process.exit(0); });
if (!PREVIEW) console.log(`play: ${src} to ${port}, ${RINGS} rings x ${STEPS} steps, r ${R}${TUBE ? ' (tube)' : ''}, ${BW ? 'black and white' : 'dithered'}; Ctrl+C stops`);
