// Super Mario Kart as strokes: stills of a race in the first track, the game's own picture beside them.
//   node still.js [FRAME ...] [FRAME:BUTTONS ...] [FRAME@X,Y,HEADING ...] [FRAME=ADDRESS,BYTE ...] [--scope]     into build/snes/still; --scope: for 10 x 8 cm instead of the round screen
const fs = require('fs'), path = require('path'), { execFileSync } = require('child_process');
const { build, SNES, ROM } = require('./build');
const { orbits, phosphor, png } = require('../orbit-game/orbits');
const OUT = path.join(SNES, 'still'), wide = process.argv.includes('--scope');
fs.mkdirSync(OUT, { recursive: true });
const args = process.argv.slice(2).filter(a => /^\d+$/.test(a)).map(Number), frames = args.length ? args : [2280, 2500, 2700];
const HOST = build('smk_host', ['smk_host.c']), STILL = build('still_host', ['still_host.c', 'smklines.c', 'smkdrivers.c']);
// Through the menus (one player, GP, 50cc, Mario, Mushroom Cup), then full throttle
const keys = ['485:u', '490:-', ...Array.from({ length: 13 }, (_, i) => [`${420 + 90 * i}:B`, `${428 + 90 * i}:-`]).flat(), '2300:B', ...process.argv.slice(2).filter(a => /^\d+[:@=]/.test(a))];
const log = execFileSync(HOST, [ROM, Math.max(...frames), ...keys, `--dir=${OUT}`, '--log', `--shot=${frames}`]).toString();
for (const f of frames) {
  const cam = [...log.match(new RegExp(`^${f}: .*$`, 'm'))[0].matchAll(/camera ([-\d ]+?) ->/g)].map(m => m[1].split(' '))[1];   // the first is the map's
  const r = require('child_process').spawnSync(STILL, [path.join(OUT, f + '.ram'), wide ? '1' : '0', ...cam], { maxBuffer: 1 << 24 }), o = r.stdout;
  const n = o.readInt32LE(0), s = Array.from({ length: n }, (_, i) => { const p = 4 + 20 * i; return { t: o[p] ? 'e' : 'l', mask: o[p + 1], part: o[p + 2], v: [0, 1, 2, 3].map(k => o.readFloatLE(p + 4 + 4 * k)) }; });
  const q = orbits(s, wide ? 0 : 1.3), tot = q.lit + q.dark, one = path.join(OUT, f + '.png'), N = 900;
  png(phosphor(q, N, !wide), N, N, one);
  execFileSync('ffmpeg', ['-loglevel', 'error', '-y', '-i', path.join(OUT, f + '.ppm'), '-i', one, '-filter_complex', `[0]scale=960:900:flags=neighbor[a];[a][1]hstack`, path.join(OUT, f + '-game.png')]);
  console.log(`${f}: ${r.stderr}${n} strokes, ${tot} orbits (karts ${q.counts[0] + q.counts[1]}, road ${q.counts[2]}, dim ${q.counts[3]}, moves ${q.dark}): ${(31250 / tot).toFixed(0)} a second`);
}
