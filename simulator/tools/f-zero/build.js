// Builds a program with F-Zero's emulator: LakeSnes (build/snes/lakesnes), unchanged, as Mario Kart's (its `make get`),
// here without a maths chip and with a tap at the picture chip's lines (ppu1.c)
const fs = require('fs'), path = require('path'), { execFileSync } = require('child_process');
const SNES = path.join(__dirname, '..', '..', '..', 'build', 'snes'), LAKE = path.join(SNES, 'lakesnes', 'snes'), OUT = path.join(SNES, 'fzero'), OBJ = path.join(OUT, 'obj');
const ROM = [path.join(SNES, 'F-Zero (USA).sfc'), path.join(SNES, 'f-zero_202501', 'F-Zero (USA).sfc')].find(fs.existsSync);
// what ppu1.c takes the place of
const RENAMED = { 'ppu.c': ['ppu_runLine'] };
function build(name, files, flags = []) {
  if (!fs.existsSync(LAKE) || !ROM) { console.error(`The emulator or the game is missing in ${SNES}: README.md says where from`); process.exit(1); }
  fs.mkdirSync(OBJ, { recursive: true });
  const LIB = path.join(OBJ, 'liblake.a'), exe = path.join(OBJ, name), cc = (tool, a) => execFileSync(tool, a, { stdio: 'inherit' });
  if (!fs.existsSync(LIB)) {
    const list = fs.readdirSync(LAKE).filter(f => f.endsWith('.c'));
    for (const f of list) cc('cc', ['-O2', '-w', ...(RENAMED[f] || []).map(x => `-D${x}=lake_${x}`), '-c', path.join(LAKE, f), '-o', path.join(OBJ, f.replace(/c$/, 'o'))]);
    cc('ar', ['rcs', LIB, ...list.map(f => path.join(OBJ, f.replace(/c$/, 'o')))]);
  }
  const tmp = `${exe}.${process.pid}`;
  cc('cc', ['-std=gnu11', '-O2', '-Wall', '-Wextra', '-Wdouble-promotion', '-isystem', LAKE, '-I', __dirname, ...['ppu1.c', ...files].map(f => path.join(__dirname, f)), LIB, ...flags, '-lm', '-o', tmp]);
  fs.renameSync(tmp, exe);   // whole, also when two run at once
  return exe;
}
module.exports = { build, SNES, OUT, ROM };
