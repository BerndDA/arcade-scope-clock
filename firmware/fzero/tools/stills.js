// The Pico's scenes on the Mac, all of simulator/tools/f-zero/scenes.js: stills in build/fzero/stills, one sheet of all
// there (make check; WIDE=1: as on a scope). An empty picture is an error
const fs = require('fs'), path = require('path');
const run = require('util').promisify(require('child_process').execFile);
const { orbits, phosphor, png } = require('../../../simulator/tools/orbit-game/orbits');
const { SCENES } = require('../../../simulator/tools/f-zero/scenes.js');
const H = path.join(__dirname, '..', 'build-host'), OUT = path.join(__dirname, '..', '..', '..', 'build', 'fzero', 'stills'), wide = !!process.env.WIDE, N = 320, ACROSS = 10;
fs.mkdirSync(OUT, { recursive: true });
Promise.all(Object.entries(SCENES).map(async ([name, [keys, frames]]) => {
  const file = path.join(H, `scene-${name}.bin`);
  const { stdout } = await run(path.join(H, 'scene'), [...['fzero.sfc', 'tracks.bin'].map(f => path.join(H, f)), file, wide ? '1' : '0', ...frames, '--', ...keys]);
  const o = fs.readFileSync(file), says = stdout.trim().split('\n'), pics = [];
  for (let p = 0; p < o.length;) {
    const n = o.readInt32LE(p + 4); p += 8;
    const s = Array.from({ length: n }, (_, i) => { const q = p + 20 * i; return { t: o[q] ? 'e' : 'l', mask: o[q + 1], part: o[q + 2], v: [0, 1, 2, 3].map(k => o.readFloatLE(q + 4 + 4 * k)) }; });
    p += 20 * n;
    const q = orbits(s, wide ? 0 : 1.3), all = q.lit + q.dark;
    pics.push(phosphor(q, N, !wide));
    says[pics.length - 1] += `, ${all} orbits`;
    if (!n || all > 490) { says[pics.length - 1] += n ? ' (made darker)' : ' AN EMPTY PICTURE'; if (!n) process.exitCode = 1; }
  }
  return { name, says, pics };
})).then(all => {
  for (const { name, says } of all) console.log(says.map(s => `${name} ${s}`).join('\n'));
  const pics = all.flatMap(a => a.pics), rows = Math.ceil(pics.length / ACROSS), k = pics[0].length / (N * N), sheet = new Uint8Array(N * N * k * ACROSS * rows);
  pics.forEach((p, i) => { for (let y = 0; y < N; y++) sheet.set(p.subarray(y * N * k, (y + 1) * N * k), k * (((Math.floor(i / ACROSS) * N + y) * ACROSS + i % ACROSS) * N)); });
  png(sheet, N * ACROSS, N * rows, path.join(OUT, 'all.png'));
}).catch(e => { console.error(e); process.exitCode = 1; });
