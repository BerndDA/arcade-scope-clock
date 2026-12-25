// The Pico's scenes on the Mac, all of simulator/tools/mario-world/scenes.js: stills in build/marioworld/stills, one sheet of
// all there (make check; WIDE=1: as on a scope; LATE=N: the other core's work ready N frames later). And every level flown
// through. Too many strokes for the Pico's room, or a picture that is empty in a level for long, is an error
const fs = require('fs'), path = require('path'), os = require('os');
const run = require('util').promisify(require('child_process').execFile);
const { orbits, phosphor, png } = require('../../../simulator/tools/orbit-game/orbits');
const { SCENES, ALL } = require('../../../simulator/tools/mario-world/scenes.js');
const H = path.join(__dirname, '..', 'build-host'), OUT = path.join(__dirname, '..', '..', '..', 'build', 'marioworld', 'stills'), wide = !!process.env.WIDE, N = 320, ACROSS = 8, ROOM = 600;
fs.mkdirSync(OUT, { recursive: true });
const jobs = Object.entries({ ...SCENES, ...ALL }), done = [];
async function one(at) {
  const [name, [frames, shots, keys]] = jobs[at], file = path.join(H, `scene-${name}.bin`);
  const { stdout } = await run(path.join(H, 'scene'), [...['smw.sfc', 'far.bin'].map(f => path.join(H, f)), file, wide ? '1' : '0', frames, shots.join(',') || '0', ...(name[0] === '0' ? ['0'] : []), ...keys]);
  const o = fs.readFileSync(file), says = stdout.trim().split('\n'), pics = [], [, most, empty] = /at most (\d+) strokes, (\d+) empty/.exec(says.pop());
  fs.unlinkSync(file);
  for (let p = 0; p < o.length;) {
    const n = o.readInt32LE(p + 4); p += 8;
    const s = Array.from({ length: n }, (_, i) => { const q = p + 20 * i; return { t: o[q] ? 'e' : 'l', mask: o[q + 1], part: o[q + 2], v: [0, 1, 2, 3].map(k => o.readFloatLE(q + 4 + 4 * k)) }; });
    p += 20 * n;
    const q = orbits(s, wide ? 0 : 1.3, undefined, true), all = q.lit + q.dark;
    pics.push(phosphor(q, N, !wide));
    says[pics.length - 1] += `, ${all} orbits${all > 490 ? ' (made darker)' : ''}`;
  }
  if (+most >= ROOM || +empty > 60) { says.push(`at most ${most} strokes, ${empty} EMPTY PICTURES`); process.exitCode = 1; }
  done[at] = { name, says, pics, most: +most };
}
let next = 0;
const worker = async () => { while (next < jobs.length) await one(next++); };
Promise.all(Array.from({ length: Math.max(1, os.cpus().length - 3) }, worker)).then(() => {
  for (const { name, says } of done) if (says.length) console.log(says.map(s => `${name} ${s}`).join('\n'));
  console.log(`${done.length} scenes, at most ${Math.max(...done.map(d => d.most))} strokes`);
  const pics = done.flatMap(a => a.pics), rows = Math.ceil(pics.length / ACROSS), k = pics[0].length / (N * N), sheet = new Uint8Array(N * N * k * ACROSS * rows);
  pics.forEach((p, i) => { for (let y = 0; y < N; y++) sheet.set(p.subarray(y * N * k, (y + 1) * N * k), k * (((Math.floor(i / ACROSS) * N + y) * ACROSS + i % ACROSS) * N)); });
  png(sheet, N * ACROSS, N * rows, path.join(OUT, 'all.png'));
}).catch(e => { console.error(e); process.exitCode = 1; });
