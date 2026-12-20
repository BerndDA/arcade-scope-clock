// A flight over GTA 1's city, drawn by gtacity.c: on the Mac as a film, or on the clock's VIDEO scene.
//   node flyover.js film [--fps=25] [--seconds=S]   build/gta/flyover.mp4: the phosphor as the clock would show it, and the orbit counts
//   node flyover.js play [--ip=A] [--once]          to the clock over Wi-Fi, 25 frames a second, round and round until Ctrl+C
//   ... --hz=50                                     50 frames a second, up to 600 orbits each instead of 1225 (the clock draws a list as long as it takes)
//   ... --inside                                    the nearer view: the clock's round screen within the game's, not around it
//   ... --nobases                                   without the walls' feet
//   node flyover.js side [--fps=25] [--seconds=S]   build/gta/flyover-side.mp4: the game's own picture (640 x 480, its textures, gtaview.c) beside the clock's,
//                                                   as far as the round screen reaches
//   node flyover.js stats                           only the counts
// The game's map file is yours to bring (build/gta/cd/GTADATA/NYC.CMP); the route is Liberty City's.
const fs = require('fs'), path = require('path'), { execFileSync, spawn } = require('child_process');
const { orbits, phosphor, TUBE } = require('../orbit-game/orbits');
const ROOT = path.join(__dirname, '..', '..', '..'), OUT = path.join(ROOT, 'build', 'gta'), HOST = path.join(OUT, 'still', 'gtacity_host');
const MAP = path.join(OUT, 'cd', 'GTADATA', 'NYC.CMP');
fs.mkdirSync(path.dirname(HOST), { recursive: true });
execFileSync('cc', ['-std=c99', '-O2', '-Wall', '-Wextra', '-Wdouble-promotion', path.join(__dirname, 'gtacity_host.c'), path.join(__dirname, 'gtacity.c'), '-lm', '-o', HOST]);

const args = process.argv.slice(2), cmd = args[0] || 'stats';
const opt = (k, d) => { const a = args.find(s => s.startsWith(`--${k}=`)); return a ? a.split('=')[1] : d; };

// ---------------------------------------------------------------- the route
// Through these points (x, y in blocks, y down as on the game's map; the camera's height in blocks), round and
// round: low over the blocks of downtown in the north-west, high over the river to the north-east, down over
// the east side and the south, high again over the western river's bend, along the bridge there (its deck
// 2 blocks up), and back north. The busiest parts of the map (the most roof edges) are where it goes low:
// along an avenue there would be only its two kerbs.
const ROUTE = [
  [24, 18, 14], [48, 24, 9.5], [72, 30, 12], [100, 40, 16], [140, 60, 21], [165, 72, 10.5], [190, 100, 14],
  [205, 135, 10], [200, 175, 12], [180, 200, 10], [150, 228, 9], [115, 215, 14], [95, 185, 18], [70, 165, 24],
  [45, 150, 11], [25, 120, 10], [15, 80, 13], [12, 45, 12],
];
// The game's screen (640 x 480) and how near it is: its pixels per block at street level, times the camera's height
const GW = 640, GH = 480, GAME = 2.0 * GH / 2 / 1.36;
// The clock's round screen shows the whole of the game's screen, its corners on the tube's edge, and more above and
// below (--inside: as before, the tube within the game's screen, nearer); FOCAL: picture units per block at street
// level, times the height
const RIM = args.includes('--inside') ? TUBE * GH / 2 / 1.36 : Math.hypot(GW / 2, GH / 2), FOCAL = GAME * TUBE / RIM;
const SPEED = h => 0.4 * h;     // blocks a second: the ground passes at about the same pace at any height
const TURN = 0.7;               // s: how slowly the picture follows the direction of flight
// Frames a second (25 looks good on the tube; --hz=50: smoother, fewer orbits a frame); the clock draws each list as long as it
// takes, 32 us an orbit, so a frame may take 31250 / FPS orbits, less a margin
const FPS = +opt('hz', 25), TARGET = Math.floor(31250 / FPS) - 25;

function at(u) {                // Catmull-Rom through ROUTE, closed; u from 0 to ROUTE.length
  const n = ROUTE.length, i = Math.floor(u), t = u - i, P = k => ROUTE[((i + k) % n + n) % n];
  return [0, 1, 2].map(c => {
    const p0 = P(-1)[c], p1 = P(0)[c], p2 = P(1)[c], p3 = P(2)[c];
    return 0.5 * (2 * p1 + (p2 - p0) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t + (3 * p1 - p0 - 3 * p2 + p3) * t * t * t);
  });
}
function flight() {             // the camera in each frame of one round
  const table = [];             // distance along the route at u
  let s = 0, last = at(0);
  for (let u = 0; u <= ROUTE.length; u += 0.002) { const p = at(u); s += Math.hypot(p[0] - last[0], p[1] - last[1]); table.push([s, u]); last = p; }
  const len = s, where = d => {   // u at distance d
    d = ((d % len) + len) % len;
    let lo = 0, hi = table.length - 1;
    while (hi - lo > 1) { const m = (lo + hi) >> 1; if (table[m][0] < d) lo = m; else hi = m; }
    const [s0, u0] = table[lo], [s1, u1] = table[hi];
    return u0 + (u1 - u0) * (d - s0) / Math.max(1e-9, s1 - s0);
  };
  const views = [];
  let d = 0, angle = null;
  for (let round = 0; round < 2; round++) {   // the first round only lets the direction settle
    for (d = round ? 0 : d; d < len;) {
      const [x, y, h] = at(where(d)), a = at(where(d + 1)), b = at(where(d - 1));
      let want = Math.atan2(a[0] - b[0], -(a[1] - b[1]));
      if (angle === null) angle = want;
      while (want - angle > Math.PI) want -= 2 * Math.PI;
      while (want - angle < -Math.PI) want += 2 * Math.PI;
      angle += (want - angle) * (1 - Math.exp(-1 / FPS / TURN));
      if (round) views.push({ x, y, h, angle });
      d += SPEED(h) / FPS;
    }
    d -= len;
  }
  return views;
}

// ---------------------------------------------------------------- the frames
function frames() {
  const views = flight();
  // the water's time (gtacity.c's WAVE_LIFE, 4 s), stretched a little so a round holds whole swings of the waves: no jump where it starts again
  const wave = Math.round(views.length / FPS / 4) * 4 / (views.length / FPS);
  const o = execFileSync(HOST, [MAP, path.join(OUT, 'cd', 'GTADATA', 'STYLE001.GRY')], { input: views.map((v, i) => `${v.x} ${v.y} ${v.h} ${FOCAL / v.h} ${v.angle} ${args.includes('--nobases') ? 15 : 31} ${i / FPS * wave}\n`).join(''), maxBuffer: 1 << 30 });
  let p = 0;
  return views.map(v => {
    const n = o.readInt32LE(p), want = o.readInt32LE(p + 4); p += 8;
    const s = Array.from({ length: n }, () => { const r = { t: o[p] ? 'e' : 'l', mask: o[p + 1], part: o[p + 2], v: [0, 1, 2, 3].map(i => o.readFloatLE(p + 4 + 4 * i)) }; p += 20; return r; });
    // the beam time per length as VICE sends it (48/16), less where the frame would be too long for the frame rate
    let bright = 48, r = orbits(s, TUBE, bright / 16);
    for (let k = 0; k < 4 && r.lit + r.dark > TARGET; k++) { bright = Math.max(8, Math.floor(bright * TARGET / (r.lit + r.dark))); r = orbits(s, TUBE, bright / 16); }
    return { v, s, want, bright, r, total: r.lit + r.dark };
  });
}
function report(all) {
  const q = all.map(f => f.total).sort((a, b) => a - b), dimmed = all.filter(f => f.bright < 48).length;
  console.log(`flyover: ${all.length} frames (${(all.length / FPS).toFixed(1)} s a round); orbits median ${q[q.length >> 1]}, most ${q[q.length - 1]}; `
    + `${dimmed} frames (${(100 * dimmed / all.length).toFixed(0)} %) with less beam time to stay at ${FPS} Hz (${TARGET} orbits), the least ${Math.min(...all.map(f => f.bright))}/16; `
    + `strokes at most ${Math.max(...all.map(f => f.s.length))} (before leaving out ${Math.max(...all.map(f => f.want))}); `
    + `${all.filter(f => f.want > f.s.length).length} frames with some left out (at most ${Math.max(...all.map(f => f.want - f.s.length))})`);
}

if (cmd === 'stats') report(frames());
else if (cmd === 'film') {
  const fps = +opt('fps', 25), secs = +opt('seconds', 0), all = frames(), N = 720, file = path.join(OUT, 'flyover.mp4');
  report(all);
  const pick = Array.from({ length: Math.floor(all.length / FPS * fps) }, (_, k) => all[Math.round(k * FPS / fps) % all.length]).slice(0, secs ? secs * fps : undefined);
  const ff = spawn('ffmpeg', ['-loglevel', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', `${N}x${N}`, '-r', String(fps), '-i', '-', '-pix_fmt', 'yuv420p', '-crf', '20', file], { stdio: ['pipe', 'inherit', 'inherit'] });
  (async () => {
    for (const f of pick) if (!ff.stdin.write(phosphor(f.r, N))) await new Promise(k => ff.stdin.once('drain', k));
    ff.stdin.end();
    ff.on('exit', () => console.log(`${file}: ${pick.length} frames at ${fps} a second`));
  })();
} else if (cmd === 'side') {
  // The game's picture at its resolution, the same camera and scale, as far as the clock's round screen goes (the ring):
  // what the game's own screen doesn't show is darker
  const fps = +opt('fps', 25), secs = +opt('seconds', 0), all = frames(), PX = RIM / TUBE;
  const PW = Math.max(GW, 2 * Math.ceil(RIM + 8)), N = Math.max(GH, 2 * Math.ceil(RIM + 8)), HALF = TUBE * N / 2 / RIM;
  const VIEW = path.join(OUT, 'still', 'gtaview'), STYLE = path.join(OUT, 'cd', 'GTADATA', 'STYLE001.GRY'), file = path.join(OUT, 'flyover-side.mp4');
  execFileSync('cc', ['-std=c99', '-O2', '-Wall', '-Wextra', path.join(__dirname, 'gtaview.c'), '-lm', '-o', VIEW]);
  report(all);
  const pick = Array.from({ length: Math.floor(all.length / FPS * fps) }, (_, k) => all[Math.round(k * FPS / fps) % all.length]).slice(0, secs ? secs * fps : undefined);
  const game = spawn(VIEW, [MAP, STYLE, String(PW), String(N), String(PX)], { stdio: ['pipe', 'pipe', 'inherit'] });
  game.stdin.end(pick.map(f => `${f.v.x} ${f.v.y} ${f.v.h} ${FOCAL / f.v.h} ${f.v.angle}\n`).join(''));
  const ring = [], off = [];   // the round screen's edge on the game's picture, and what lies beyond the game's screen
  for (let y = 0; y < N; y++) for (let x = 0; x < PW; x++) {
    const dx = x + .5 - PW / 2, dy = y + .5 - N / 2, r = Math.hypot(dx, dy) / PX;
    if (Math.abs(r - TUBE) < 0.6 / PX * 1.5) ring.push(3 * (y * PW + x)); else if (Math.abs(dx) > GW / 2 || Math.abs(dy) > GH / 2) off.push(3 * (y * PW + x));
  }
  const W = PW + N, ff = spawn('ffmpeg', ['-loglevel', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', `${W}x${N}`, '-r', String(fps), '-i', '-', '-pix_fmt', 'yuv420p', '-crf', '18', file], { stdio: ['pipe', 'inherit', 'inherit'] });
  let buf = Buffer.alloc(0), k = 0;
  game.stdout.on('data', async chunk => {
    buf = Buffer.concat([buf, chunk]);
    while (buf.length >= PW * N * 3) {
      const g = buf.subarray(0, PW * N * 3), out = Buffer.alloc(W * N * 3), ph = phosphor(pick[k++].r, N, true, HALF);
      for (const o of off) { g[o] = g[o] * 0.4; g[o + 1] = g[o + 1] * 0.4; g[o + 2] = g[o + 2] * 0.4; }
      for (const o of ring) { g[o] = (g[o] + 3 * 255) >> 2; g[o + 1] = (g[o + 1] + 3 * 255) >> 2; g[o + 2] = (g[o + 2] + 3 * 120) >> 2; }
      for (let y = 0; y < N; y++) { g.copy(out, y * W * 3, y * PW * 3, (y + 1) * PW * 3); ph.copy(out, (y * W + PW) * 3, y * N * 3, (y + 1) * N * 3); }
      buf = buf.subarray(PW * N * 3);
      if (!ff.stdin.write(out)) { game.stdout.pause(); ff.stdin.once('drain', () => game.stdout.resume()); }
    }
  });
  game.on('exit', () => { ff.stdin.end(); ff.on('exit', () => console.log(`${file}: ${k} frames at ${fps} a second`)); });
} else if (cmd === 'play') play(frames());
else { console.error('node flyover.js film | side | play | stats'); process.exit(2); }

// ---------------------------------------------------------------- to the clock (firmware/controller/src/scenes/video.h)
// "SVS1", u32 frame, u32 when to show it (ms, our clock), u16 shapes, u16 first, u16 in this packet, u16 delay
// (ms), u16 beam time per length (1/16), then 10 bytes a shape: u8 kind (+ 0x80: dim), u8 octants, i16 x 4 (1/8192)
function play(all) {
  report(all);
  const PORT = 5004, DELAY = 100, PER = 144, ONCE = args.includes('--once');
  const packets = all.map(f => {
    const out = [];
    for (let i = 0; i < f.s.length; i += PER) {
      const n = Math.min(PER, f.s.length - i), b = Buffer.alloc(22 + 10 * n);
      b.write('SVS1', 0, 'latin1');
      b.writeUInt16LE(f.s.length, 12); b.writeUInt16LE(i, 14); b.writeUInt16LE(n, 16); b.writeUInt16LE(DELAY, 18); b.writeUInt16LE(f.bright, 20);
      for (let j = 0; j < n; j++) {
        const s = f.s[i + j], o = 22 + 10 * j;
        b[o] = (s.t === 'e' ? 1 : 0) | (s.part === 3 ? 0x80 : 0); b[o + 1] = s.mask;
        for (let k = 0; k < 4; k++) b.writeInt16LE(Math.max(-32767, Math.min(32767, Math.round(s.v[k] * 8192))), o + 2 + 2 * k);
      }
      out.push(b);
    }
    return out;
  });
  const sock = require('dgram').createSocket('udp4');
  let clock = null, open = false, t0 = 0, next = 0, no = 0, tries = 0, stopping = false;
  sock.on('message', (m, from) => {
    const t = m.toString();
    if (t.startsWith('SVU!') || t.startsWith('SVU-')) {
      if (!clock) console.log(`flyover: the clock is at ${from.address}${t[3] === '-' ? ', in another scene: it switches to VIDEO (once its menu is closed)' : ''}`);
      clock = from.address;
      if (t[3] === '!' && !open) { open = true; t0 = Date.now() + 2 * DELAY; next = 0; console.log('flyover: flying; Ctrl+C stops'); }
    } else if (clock && from.address === clock) console.log(`clock: ${t.trim()}`);
  });
  sock.on('error', e => console.error(`udp: ${e.message}`));
  const ip = opt('ip', null), bcast = ip ? [ip] : Object.values(require('os').networkInterfaces()).flat()
    .filter(i => i.family === 'IPv4' && !i.internal)
    .map(i => { const m = i.netmask.split('.'); return i.address.split('.').map((b, k) => (+b | ~m[k]) & 255).join('.'); });
  const ask = () => {
    if (stopping) return;
    if (clock) sock.send('SVU?', PORT, clock, () => {});
    else {
      if (++tries === 20) console.log('flyover: no answer yet, still asking. Is the clock on, and in the same network? Its VIDEO scene shows its address (--ip=)');
      for (const a of bcast) sock.send('SVU?', PORT, a, () => {});
    }
    setTimeout(ask, open ? 1000 : 500);
  };
  sock.bind(0, () => { sock.setBroadcast(true); ask(); });
  setInterval(() => {   // each frame DELAY ms before it is to be shown
    if (!open || stopping) return;
    const now = Date.now();
    while (t0 + next * 1000 / FPS - DELAY <= now) {
      const k = next % all.length, show = Math.round(t0 + next * 1000 / FPS);
      if (ONCE && next >= all.length) return stop();
      if (show >= now - 20) for (const b of packets[k]) { b.writeUInt32LE(no, 4); b.writeUInt32LE(show >>> 0, 8); sock.send(b, PORT, clock, () => {}); }
      no = (no + 1) >>> 0;
      next++;
      if (next % (FPS * 10) === 0) console.log(`flyover: ${(next / FPS).toFixed(0)} s`);
    }
  }, 5);
  function stop() {
    if (stopping) return;
    stopping = true;
    if (!clock) process.exit(0);
    for (let i = 0; i < 3; i++) setTimeout(() => sock.send('SVU.', PORT, clock, () => {}), 30 * i);   // the clock goes back to its scene
    setTimeout(() => process.exit(0), 150);
  }
  for (const s of ['SIGINT', 'SIGTERM']) process.on(s, stop);
}
