// Builds a program with Super Mario World's emulator: LakeSnes (build/snes/lakesnes), unchanged, as F-Zero's
const fs = require('fs'), path = require('path'), { execFileSync } = require('child_process');
const SNES = path.join(__dirname, '..', '..', '..', 'build', 'snes'), LAKE = path.join(SNES, 'lakesnes', 'snes'), OUT = path.join(SNES, 'smw'), OBJ = path.join(OUT, 'obj');
const SCOPE = path.join(__dirname, '..', '..', '..', 'firmware', 'common', 'scope'), ROM = path.join(SNES, 'Super Mario World (USA).sfc');
const OURS = ['smwdraw.c', 'smwlines.c', 'smwhero.c', 'smwmenus.c'];
function build(name, files, flags = []) {
  if (!fs.existsSync(LAKE) || !fs.existsSync(ROM)) { console.error(`The emulator or the game is missing in ${SNES}: README.md says where from`); process.exit(1); }
  fs.mkdirSync(OBJ, { recursive: true });
  const LIB = path.join(OBJ, 'liblake.a'), exe = path.join(OBJ, name), cc = (tool, a) => execFileSync(tool, a, { stdio: 'inherit' });
  if (!fs.existsSync(LIB)) {
    const list = fs.readdirSync(LAKE).filter(f => f.endsWith('.c'));
    for (const f of list) cc('cc', ['-O2', '-w', '-c', path.join(LAKE, f), '-o', path.join(OBJ, f.replace(/c$/, 'o'))]);
    cc('ar', ['rcs', LIB, ...list.map(f => path.join(OBJ, f.replace(/c$/, 'o')))]);
  }
  const tmp = `${exe}.${process.pid}`;
  cc('cc', ['-std=gnu11', '-O2', '-Wall', '-Wextra', '-Wdouble-promotion', '-isystem', LAKE, '-I', __dirname, '-I', SCOPE,
    ...[...files, ...OURS].map(f => path.join(__dirname, f)), path.join(SCOPE, 'dlist.c'), LIB, ...flags, '-lm', '-o', tmp]);
  fs.renameSync(tmp, exe);   // whole, also when two run at once
  return exe;
}
module.exports = { build, OUT, ROM };
if (require.main === module) {   // make check: all levels and scenes, our code with the sanitizers
  const { SCENES, ALL } = require('./scenes'), dir = path.join(OUT, 'check'), all = { ...SCENES, ...ALL };
  fs.mkdirSync(dir, { recursive: true });
  const out = execFileSync(build('smw_check', ['smw_host.c'], ['-g', '-fsanitize=address,undefined', '-fno-sanitize-recover=all']),
    [ROM, dir, ...Object.keys(all).map(n => `${n} ${all[n][0]} - ${all[n][2].join(' ')}`)], { stdio: ['ignore', 'pipe', 'inherit'] }).toString().trim().split('\n');
  const row = out.map(l => ({ name: l.split(' ')[0], orbits: +/(\d+) orbits/.exec(l)[1], over: +/490 in (\d+)/.exec(l)[1], of: +/of (\d+)/.exec(l)[1] })).sort((a, b) => b.orbits - a.orbits);
  if (row.length !== Object.keys(all).length) { console.error('not all of them came to their end'); process.exit(1); }
  console.log(`${row.length} scenes, ${row.reduce((s, r) => s + r.of, 0)} frames; over 490 orbits in ${row.reduce((s, r) => s + r.over, 0)}; the most:`);
  for (const r of row.slice(0, 8)) console.log(`  ${r.name}: ${r.orbits} orbits, over 490 in ${r.over} of ${r.of} frames`);
}
