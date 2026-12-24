// F-Zero in a window and, beside it, the simulated clock with its race as strokes: node play.js [--menus | --course=1..7] [--no-open]
// FZ_CLOCK=1 (or the clock's address): also on the clock over Wi-Fi, in its VIDEO scene; then the page isn't opened by itself.
// Serves the simulator on localhost and at /live the strokes, as the clock would send them over USB (pico.html?live)
const http = require('http'), fs = require('fs'), path = require('path'), { execFileSync, spawn } = require('child_process');
const { build, OUT, ROM } = require('./build');
const { GP, practice } = require('./scenes');
const SIM = path.join(__dirname, '..', '..'), SCOPE = path.join(SIM, '..', 'firmware', 'common', 'scope'), KART = path.join(__dirname, '..', 'mario-kart'), PORT = +process.env.PORT || 8767;
const course = +(process.argv.find(a => a.startsWith('--course=')) || '=0').split('=')[1];
if (!(course >= 0 && course <= 7)) { console.error('COURSE is 1 to 7'); process.exit(1); }
const way = process.argv.includes('--menus') ? [] : course ? ['--to=1840', ...practice(course).slice(0, -1)] : ['--to=1200', ...GP.slice(0, -1)];
const sdl = c => execFileSync('sdl2-config', [c]).toString().trim().split(/\s+/);
const exe = build('fz_play', ['fz_play.c', 'fzlines.c', 'fzmenus.c', '../mario-kart/smkpad.c', '../doom/clock.c'], ['-DCLOCK_ORBITS=490', '-I', KART, '-I', path.join(__dirname, '..', 'doom'), '-I', SCOPE, path.join(SCOPE, 'dlist.c'), ...sdl('--cflags'), ...sdl('--libs')]);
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
  console.log(`${page}\nThe window: arrows steer, X accelerates, Y brakes, Space or C the boost, A and D lean, Enter start, Backspace select, Esc quits\nThe clock's gamepad (Bluetooth): A accelerates, B leans, up the boost, down brakes`);
  // a window of its own to the right of the game's (which is at 40, 80 and 768 wide)
  if (!process.argv.includes('--no-open') && !process.env.FZ_CLOCK) spawn('open', ['-na', 'Google Chrome', '--args', `--app=${page}`, '--window-position=820,52', '--window-size=1400,860']);
  const game = spawn(exe, [ROM, path.join(OUT, 'fzero.srm'), ...way], { stdio: ['ignore', 'pipe', 'inherit'] });
  game.stdout.on('data', b => { for (const p of pages) if (p.writableLength < 1 << 18) p.write(b); });   // a page that sleeps gets less
  game.on('exit', c => process.exit(c || 0));
  for (const s of ['SIGINT', 'SIGTERM']) process.on(s, () => game.kill());
});
