// Super Mario World in a window and, beside it, the simulated clock with it as strokes: node play.js [--level=NUMBER] [--no-open]
// --level: straight into that level (scenes.js). SMW_CLOCK=1 (or the clock's address): also on the clock over Wi-Fi, in its VIDEO scene; then the page isn't opened by itself.
// Serves the simulator on localhost and at /live the strokes, as the clock would send them over USB (pico.html?live)
const http = require('http'), fs = require('fs'), path = require('path'), { execFileSync, spawn } = require('child_process');
const { build, OUT, ROM } = require('./build');
const { START, MAP, enter } = require('./scenes');
const SIM = path.join(__dirname, '..', '..'), SCOPE = path.join(SIM, '..', 'firmware', 'common', 'scope'), KART = path.join(__dirname, '..', 'mario-kart'), PORT = +process.env.PORT || 8768;
const level = parseInt((process.argv.find(a => a.startsWith('--level=')) || '=0').split('=')[1], 16);
if (!(level >= 0 && level < 0x5D)) { console.error('LEVEL is 1 to 5C, hexadecimal: the level\'s number on the map'); process.exit(1); }
const way = level ? [`--to=${MAP + 20}`, ...START, ...enter(level).map(k => k.replace(/^\d+/, n => MAP + +n))] : [];
const sdl = c => execFileSync('sdl2-config', [c]).toString().trim().split(/\s+/);
const exe = build('smw_play', ['smw_play.c', '../mario-kart/smkpad.c', '../doom/clock.c'], ['-DCLOCK_ORBITS=490', '-I', KART, '-I', path.join(__dirname, '..', 'doom'), ...sdl('--cflags'), ...sdl('--libs')]);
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
  console.log(`${page}\nThe window: arrows, X or Space jumps, Y or Z runs and grabs, C spins, A and D look aside, Enter start, Backspace the reserve, Esc quits\nThe clock's gamepad (Bluetooth): A jumps, B runs, MENU spins, VOLUME the reserve`);
  // a window of its own to the right of the game's (which is at 40, 80 and 768 wide)
  if (!process.argv.includes('--no-open') && !process.env.SMW_CLOCK) spawn('open', ['-na', 'Google Chrome', '--args', `--app=${page}`, '--window-position=820,52', '--window-size=1400,860']);
  const save = path.join(OUT, level ? 'level.srm' : 'smw.srm');
  if (level) fs.rmSync(save, { force: true });   // the way there needs a new game; yours stays as it is
  const game = spawn(exe, [ROM, save, ...way], { stdio: ['ignore', 'pipe', 'inherit'] });
  game.stdout.on('data', b => { for (const p of pages) if (p.writableLength < 1 << 18) p.write(b); });   // a page that sleeps gets less
  game.on('exit', c => process.exit(c || 0));
  for (const s of ['SIGINT', 'SIGTERM']) process.on(s, () => game.kill());
});
