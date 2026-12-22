// marioland_test's orbits as the tube shows them, beside the Game Boy's picture: still.js OUT.png PREFIX FRAME ...
const fs = require('fs'), { execFileSync } = require('child_process');
const { phosphor, png, GX, GY } = require('../../../../simulator/tools/orbit-game/orbits.js');
const [out, prefix, ...frames] = process.argv.slice(2), N = 720;
for (const f of frames) {
  const items = JSON.parse(fs.readFileSync(`${prefix}-${f}.json`)).map(([sx, sy, px, py, mux, mask, rep, every]) =>
    ({ ax: sx / 65535 * .96 / GX, ay: sy / 65535 * .96 / GY, px, py, mux, mask, rep: rep / Math.max(1, every) }));
  png(phosphor({ items }, N), N, N, `${prefix}-${f}.png`);
  execFileSync('ffmpeg', ['-loglevel', 'error', '-y', '-i', `${prefix}-${f}.pgm`, '-i', `${prefix}-${f}.png`, '-filter_complex',
    '[0]scale=640:576:flags=neighbor,format=rgb24,pad=640:720:0:72[a];[a][1]hstack', `${prefix}-${f}-both.png`]);
}
const n = frames.length, cols = n > 1 ? 2 : 1;
execFileSync('ffmpeg', ['-loglevel', 'error', '-y', ...frames.flatMap(f => ['-i', `${prefix}-${f}-both.png`]), '-filter_complex',
  n > 1 ? `concat=n=${n},tile=${cols}x${Math.ceil(n / cols)}` : 'null', '-frames:v', '1', out]);
