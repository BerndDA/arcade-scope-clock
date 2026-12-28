// marioland_test's orbits as the tube shows them, or with --scope a scope (its 10 x 8 cm framed), beside the Game Boy's picture: still.js OUT.png PREFIX FRAME ...
const fs = require('fs'), { execFileSync } = require('child_process');
const { phosphor, png, GX, GY } = require('../../../../simulator/tools/orbit-game/orbits.js');
const [out, prefix, ...frames] = process.argv.slice(2).filter(a => a !== '--scope'), N = 720, SCOPE = process.argv.includes('--scope');
for (const f of frames) {
  const items = JSON.parse(fs.readFileSync(`${prefix}-${f}.json`)).map(([sx, sy, px, py, mux, mask, rep, every]) =>
    ({ ax: sx / 65535 * .96 / GX, ay: sy / 65535 * .96 / GY, px, py, mux, mask, rep: rep / Math.max(1, every) }));
  png(phosphor({ items }, N, !SCOPE), N, N, `${prefix}-${f}.png`);
  execFileSync('ffmpeg', ['-loglevel', 'error', '-y', '-i', `${prefix}-${f}.pgm`, '-i', `${prefix}-${f}.png`, '-filter_complex',
    '[0]scale=640:576:flags=neighbor,format=rgb24,pad=640:720:0:72[a];[1]' + (SCOPE ? 'drawbox=2:74:716:572:gray@0.5:1' : 'null') + '[b];[a][b]hstack', `${prefix}-${f}-both.png`]);
}
const n = frames.length, cols = n > 1 ? 2 : 1;
execFileSync('ffmpeg', ['-loglevel', 'error', '-y', ...frames.flatMap(f => ['-i', `${prefix}-${f}-both.png`]), '-filter_complex',
  n > 1 ? `concat=n=${n},tile=${cols}x${Math.ceil(n / cols)}` : 'null', '-frames:v', '1', out]);
