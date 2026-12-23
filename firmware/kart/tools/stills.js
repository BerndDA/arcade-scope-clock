// The Pico's scenes on the Mac, all of simulator/tools/mario-kart/scenes.js: stills in build/kart/stills (make check;
// WIDE=1: as on a scope). An empty picture is an error
const fs = require('fs'), path = require('path');
const run = require('util').promisify(require('child_process').execFile);
const { RUNS } = require('../../../simulator/tools/mario-kart/scenes.js');
const H = path.join(__dirname, '..', 'build-host'), OUT = path.join(__dirname, '..', '..', '..', 'build', 'kart', 'stills'), wide = !!process.env.WIDE;
const jobs = { drive: { keys: [], frames: [100, 240, 700, 1650, 1900, 2100, 2300] }, ...RUNS };
Promise.all(Object.entries(jobs).map(async ([name, { keys, frames }]) => {
  const dir = path.join(OUT, name), file = path.join(H, `scene-${name}.bin`);
  const a = await run(path.join(H, 'scene'), [...['kart.sfc', 'ipl.bin', 'tracks.bin'].map(f => path.join(H, f)), file, wide ? '1' : '0', ...frames, ...(keys.length ? ['--', ...keys] : [])]);
  const b = await run('node', [path.join(__dirname, 'still.js'), file, dir, ...(wide ? ['--scope'] : [])]);
  const l = b.stdout.trim().split('\n');
  a.stdout.trim().split('\n').forEach((s, i) => console.log(`${name} ${s}${l[i] ? ', ' + l[i].split(', ')[1] : ''}`));
  if (/ 0 strokes/.test(a.stdout)) { console.log(`${name}: an empty picture`); process.exitCode = 1; }
})).catch(e => { console.error(e); process.exitCode = 1; });
