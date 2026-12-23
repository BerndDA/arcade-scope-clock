// Super Mario Kart's other scenes as strokes: stills of the menus, the results, the winners and what is written over
// a race, each beside the game's own picture:   node menus.js [NAME ...] [--scope]     into build/snes/menus
const fs = require('fs'), path = require('path'), { execFile, execFileSync, spawnSync } = require('child_process');
const { build, SNES, ROM } = require('./build');
const { RUNS } = require('./scenes');
const { orbits, phosphor, png } = require('../orbit-game/orbits');
const OUT = path.join(SNES, 'menus'), wide = process.argv.includes('--scope'), only = process.argv.slice(2).filter(a => a[0] !== '-');
const HOST = build('smk_host', ['smk_host.c']);
const SCOPE = path.join(__dirname, '..', '..', '..', 'firmware', 'common', 'scope');
const MENU = build('menu_host', ['menu_host.c', 'smkmenus.c', 'smklines.c', 'smkdrivers.c'], ['-I', SCOPE, path.join(SCOPE, 'dlist.c')]);

async function run(name) {
  const { keys, frames } = RUNS[name], dir = path.join(OUT, name), shots = [460, ...frames];
  fs.mkdirSync(dir, { recursive: true });
  const log = await new Promise((ok, no) => execFile(HOST, [ROM, String(Math.max(...shots)), ...keys, `--dir=${dir}`, '--log', `--shot=${shots}`], { maxBuffer: 1 << 26 }, (e, o) => e ? no(e) : ok(o)));
  for (const f of frames) {
    const l = log.match(new RegExp(`^${f}: .*$`, 'm'))[0], cams = [...l.matchAll(/camera ([-\d ]+?) ->/g)].map(m => m[1].split(' '));
    // a game that waits has no camera: the last one before it
    const all = log.slice(0, log.indexOf(l)).split('\n').reverse().map(q => [...q.matchAll(/camera ([-\d ]+?) ->/g)].map(m => m[1].split(' '))).find(c => c.length > 1);
    const cam = (cams.length > 1 ? cams : all || [])[1] || [], t = l.match(/screen \w+ for (\d+)/)[1];
    const r = spawnSync(MENU, [path.join(dir, '460.ram'), path.join(dir, f + '.ram'), wide ? '1' : '0', t, ...cam], { maxBuffer: 1 << 24 }), o = r.stdout;
    if (r.status) { console.error(`${name} ${f}: ${r.stderr}`); process.exitCode = 1; continue; }
    const n = o.readInt32LE(0), s = Array.from({ length: n }, (_, i) => { const p = 4 + 20 * i; return { t: o[p] ? 'e' : 'l', mask: o[p + 1], part: o[p + 2], v: [0, 1, 2, 3].map(k => o.readFloatLE(p + 4 + 4 * k)) }; });
    const q = orbits(s, wide ? 0 : 1.3), one = path.join(dir, f + '.png'), N = 720;
    png(phosphor(q, N, !wide), N, N, one);
    execFileSync('ffmpeg', ['-loglevel', 'error', '-y', '-i', path.join(dir, f + '.ppm'), '-i', one, '-filter_complex', '[0]scale=768:720:flags=neighbor[a];[a][1]hstack', path.join(dir, f + '-game.png')]);
    console.log(`${name} ${f}: ${l.match(/screen \w+ for \d+/)[0]}, ${n} strokes, ${q.lit + q.dark} orbits${n === 1024 ? ' FULL' : ''}`);
  }
}
Promise.all(Object.keys(RUNS).filter(n => !only.length || only.includes(n)).map(run));
