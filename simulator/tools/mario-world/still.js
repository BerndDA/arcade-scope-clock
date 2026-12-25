// Super Mario World as strokes: stills, the game's own picture beside them, into build/snes/smw/scenes, and all on one sheet, all.png
//   node still.js [NAME ...] [--round]    the scenes of scenes.js; --round: for the round screen, not 10 x 8 cm
if (!process.argv.includes('--round')) process.argv.push('--scope');   // orbits.js looks for it
const fs = require('fs'), path = require('path'), { execFileSync } = require('child_process');
const { build, OUT, ROM } = require('./build');
const { SCENES } = require('./scenes');
const { orbits, phosphor } = require('../orbit-game/orbits');
const wide = !process.argv.includes('--round'), only = process.argv.slice(2).filter(a => SCENES[a]), names = only.length ? only : Object.keys(SCENES);
const DIR = path.join(OUT, 'scenes');
fs.mkdirSync(DIR, { recursive: true });
execFileSync(build('smw_host', ['smw_host.c']), [ROM, DIR, ...names.map(n => `${n} ${SCENES[n][0]} ${SCENES[n][1]} ${SCENES[n][2].join(' ')}`)], { stdio: 'inherit', env: { ...process.env, ...(wide ? {} : { SMW_ROUND: '1' }) } });
const all = names.flatMap(n => SCENES[n][1].map(f => `${n}-${f}`)), N = 480, GW = 512, W = GW + N, cols = Math.min(all.length, +process.env.COLS || 3), rows = Math.ceil(all.length / cols), sheet = Buffer.alloc(cols * W * rows * N * 3);
all.forEach((name, i) => {
  const o = fs.readFileSync(path.join(DIR, name + '.shapes')), s = Array.from({ length: o.length / 20 }, (_, k) => { const p = 20 * k; return { t: o[p] ? 'e' : 'l', mask: o[p + 1], part: o[p + 2], v: [0, 1, 2, 3].map(j => o.readFloatLE(p + 4 + 4 * j)) }; });
  const q = orbits(s, wide ? 0 : 1.3, undefined, true), ours = phosphor(q, N, !wide), game = fs.readFileSync(path.join(DIR, name + '.ppm')).subarray(-256 * 240 * 3), at = (i % cols) * W, top = (i / cols | 0) * N;
  for (let y = 0; y < N; y++) {
    const to = 3 * ((top + y) * cols * W + at);
    for (let x = 0; x < GW; x++) game.copy(sheet, to + 3 * x, 3 * (256 * (y >> 1) + (x >> 1)), 3 * (256 * (y >> 1) + (x >> 1)) + 3);
    ours.copy(sheet, to + 3 * GW, 3 * N * y, 3 * N * (y + 1));
  }
  console.log(`${name}: ${s.length} strokes, ${q.lit + q.dark} orbits (hero ${q.counts[0]}, others ${q.counts[1]}, field ${q.counts[2]}, dim ${q.counts[3]}, moves ${q.dark})`);
});
const out = path.join(DIR, only.length ? 'some.png' : 'all.png');
execFileSync('ffmpeg', ['-loglevel', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', `${cols * W}x${rows * N}`, '-i', '-', out], { input: sheet, maxBuffer: 1 << 28, stdio: ['pipe', 'inherit', 'ignore'] });
console.log(out);
