// What the Pico shows right now, as a picture: node tools/shot.js out.png < <(python3 tools/say.py 3 p)
const { orbits, phosphor, png } = require('../../../simulator/tools/orbit-game/orbits');
const lines = require('fs').readFileSync(0, 'utf8').split(/\r?\n/), at = lines.findLastIndex(l => l.startsWith('picture ')), end = lines.indexOf('end', at);
if (at < 0 || end < 0) { console.error('no picture'); process.exit(1); }
const s = lines.slice(at + 1, end).map(l => l.split(' ').map(Number)).map(([cx, cy, rx, ry, mux, mask, , bright]) => {
  const [x, y, a, b] = [cx, cy, rx, ry].map(v => v / 1e4), k = mux === 2 ? -b : mux === 1 ? b : 0;
  return mux ? { t: 'l', mask: 255, part: bright ? 2 : 3, v: [x - a, y - k, x + a, y + k] } : { t: 'e', mask, part: bright ? 2 : 3, v: [x, y, a, b] };
});
const N = 720;
png(phosphor(orbits(s), N), N, N, process.argv[2]);
console.log(lines[at] + ' (shapes, dropped, orbits)');
