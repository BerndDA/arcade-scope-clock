// Super Mario Kart in a window, its race as strokes in the viewer page: node play.js [--menus] [--no-open]
// SMK_CLOCK=1 (or the clock's address): also on the clock, in its VIDEO scene; then the page isn't opened by itself.
// Serves the simulator on localhost and at /live the strokes, as the clock would send them over USB (pico.html?live)
const http = require('http'), fs = require('fs'), path = require('path'), { execFileSync, spawn } = require('child_process');
const { build, SNES, ROM } = require('./build');
const SIM = path.join(__dirname, '..', '..'), SCOPE = path.join(SIM, '..', 'firmware', 'common', 'scope'), PORT = +process.env.PORT || 8766;
const sdl = c => execFileSync('sdl2-config', [c]).toString().trim().split(/\s+/);
const exe = build('smk_play', ['smk_play.c', 'smklines.c', 'smkdrivers.c', 'smksid.c', 'smkpad.c', '../doom/clock.c'], ['-DCLOCK_ORBITS=490', '-I', path.join(__dirname, '..', 'doom'), '-I', SCOPE, path.join(SCOPE, 'dlist.c'), ...sdl('--cflags'), ...sdl('--libs')]);
const TYPE = { '.html': 'text/html', '.js': 'text/javascript', '.css': 'text/css' };
const pages = new Set();
const server = http.createServer((q, r) => {
  const url = decodeURIComponent(q.url.split('?')[0]);
  if (url === '/live') {
    r.writeHead(200, { 'Content-Type': 'application/octet-stream', 'Cache-Control': 'no-store' });
    r.flushHeaders();
    pages.add(r);
    return void r.on('close', () => pages.delete(r));
  }
  const f = path.join(SIM, path.normalize(url));
  if (!f.startsWith(SIM + path.sep) || !TYPE[path.extname(f)] || !fs.existsSync(f)) { r.writeHead(404); return void r.end(); }
  r.writeHead(200, { 'Content-Type': TYPE[path.extname(f)], 'Cache-Control': 'no-store' });
  fs.createReadStream(f).pipe(r);
});
server.on('error', e => { console.error(e.message); process.exit(1); });
server.listen(PORT, '127.0.0.1', () => {
  const page = `http://localhost:${PORT}/pico.html?live`;
  console.log(`${page}\nThe window: arrows steer, X accelerates, Y brakes, Space or A hops and drifts, C the item, Enter start, Esc quits\nThe clock's gamepad (Bluetooth): A accelerates, B hops and drifts, up the item, down brakes`);
  if (!process.argv.includes('--no-open') && !process.env.SMK_CLOCK) spawn('open', ['-a', 'Google Chrome', page]);
  const game = spawn(exe, [ROM, path.join(SNES, 'kart.srm'), ...(process.argv.includes('--menus') ? ['--menus'] : [])], { stdio: ['ignore', 'pipe', 'inherit'] });
  game.stdout.on('data', b => { for (const p of pages) if (p.writableLength < 1 << 18) p.write(b); });   // a page that sleeps gets less
  game.on('exit', c => process.exit(c || 0));
  for (const s of ['SIGINT', 'SIGTERM']) process.on(s, () => game.kill());
});
