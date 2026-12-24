// F-Zero as strokes: stills, the game's own picture beside them, into build/snes/fzero/still
//   node still.js [FRAME ...] [FRAME:BUTTONS ...] [FRAME=ADDRESS,BYTE ...] [--course=1..7] [--round]   a race
//   node still.js --scenes [NAME ...] [--round]   the menus, the words over a race, its end (scenes.js), and all on one sheet
// Without --course the first Grand Prix race; with it PRACTICE, alone on that course. --round: for the round screen, not 10 x 8 cm
if (!process.argv.includes('--round')) process.argv.push('--scope');   // orbits.js looks for it
const fs = require('fs'), path = require('path'), { execFileSync, spawnSync, spawn } = require('child_process');
const { build, OUT, ROM } = require('./build');
const { GP, practice, SCENES } = require('./scenes');
const { orbits, phosphor, png } = require('../orbit-game/orbits');
const SCOPE = path.join(__dirname, '..', '..', '..', 'firmware', 'common', 'scope');
const wide = !process.argv.includes('--round'), course = +(process.argv.find(a => a.startsWith('--course=')) || '=0').split('=')[1];
const args = process.argv.slice(2).filter(a => /^\d+$/.test(a)).map(Number), frames = args.length ? args : [1480, 1600, 1800, 2000];
const HOST = build('fz_host', ['fz_host.c']), STILL = build('still_host', ['still_host.c', 'fzlines.c', 'fzmenus.c'], ['-I', SCOPE, path.join(SCOPE, 'dlist.c')]);

function still(DIR, f) {   // of the files the host left
  const r = spawnSync(STILL, [path.join(DIR, `${f}`), wide ? '1' : '0', `${f}`], { maxBuffer: 1 << 24 }), o = r.stdout;
  const n = o.readInt32LE(0), s = Array.from({ length: n }, (_, i) => { const p = 4 + 20 * i; return { t: o[p] ? 'e' : 'l', mask: o[p + 1], part: o[p + 2], v: [0, 1, 2, 3].map(k => o.readFloatLE(p + 4 + 4 * k)) }; });
  const q = orbits(s, wide ? 0 : 1.3), tot = q.lit + q.dark, one = path.join(DIR, f + '.png'), N = 900;
  png(phosphor(q, N, !wide), N, N, one);
  execFileSync('ffmpeg', ['-loglevel', 'error', '-y', '-i', path.join(DIR, f + '.ppm'), '-i', one, '-filter_complex', `[0]scale=960:900:flags=neighbor[a];[a][1]hstack`, path.join(DIR, f + '-game.png')]);
  console.log(`${path.basename(DIR)} ${f}: ${r.stderr}${n} strokes, ${tot} orbits (hero ${q.counts[0]}, bright ${q.counts[1]}, field ${q.counts[2]}, dim ${q.counts[3]}, moves ${q.dark}): ${(31250 / tot).toFixed(0)} a second`);
  return path.join(DIR, f + '-game.png');
}
const host = (DIR, keys, list) => new Promise((ok, no) => {
  fs.mkdirSync(DIR, { recursive: true });
  spawn(HOST, [ROM, Math.max(...list), ...keys, `--dir=${DIR}`, `--shot=${list}`], { stdio: 'inherit' }).on('exit', c => c ? no(Error(`${DIR}: ${c}`)) : ok());
});

(async () => {
  if (process.argv.includes('--scenes')) {
    const only = process.argv.slice(2).filter(a => SCENES[a]), names = only.length ? only : Object.keys(SCENES), dir = n => path.join(OUT, 'scenes', n);
    await Promise.all(names.map(n => host(dir(n), ...SCENES[n])));
    const all = names.flatMap(n => SCENES[n][1].map(f => still(dir(n), f))), sheet = path.join(OUT, 'scenes', 'all.png');
    execFileSync('ffmpeg', ['-loglevel', 'error', '-y', ...all.flatMap(f => ['-i', f]), '-filter_complex',
      `${all.map((_, i) => `[${i}]scale=496:240,setsar=1[s${i}];`).join('')}${all.map((_, i) => `[s${i}]`).join('')}xstack=inputs=${all.length}:fill=black:layout=${all.map((_, i) => `${i % 4 * 500}_${(i >> 2) * 244}`).join('|')}`, sheet]);
    return console.log(sheet);
  }
  const DIR = path.join(OUT, 'still' + (course || ''));
  await host(DIR, [...(course ? practice(course) : GP), ...process.argv.slice(2).filter(a => /^\d+[:=]/.test(a))], frames);
  for (const f of frames) still(DIR, f);
})().catch(e => { console.error(e.message); process.exit(1); });
