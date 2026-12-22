// Builds a program with Super Mario Kart's emulator: LakeSnes (build/snes/lakesnes) and the DSP-1 (build/snes/dsp1),
// both unchanged, once as a library, with our files around them
const fs = require('fs'), path = require('path'), { execFileSync } = require('child_process');
const SNES = path.join(__dirname, '..', '..', '..', 'build', 'snes'), LAKE = path.join(SNES, 'lakesnes', 'snes'), OBJ = path.join(SNES, 'obj');
const ROM = path.join(SNES, 'Super Mario Kart (USA).sfc');
// what cart1.c and sound1.c take the place of
const RENAMED = { 'cart.c': ['cart_read', 'cart_write'], 'dsp.c': ['dsp_write', 'dsp_cycle'] };
function build(name, files, flags = []) {
  if (!fs.existsSync(LAKE) || !fs.existsSync(ROM)) { console.error(`The emulator or the game is missing in ${SNES}: README.md says where from`); process.exit(1); }
  fs.mkdirSync(OBJ, { recursive: true });
  const LIB = path.join(OBJ, 'liblake2.a'), exe = path.join(OBJ, name), cc = (tool, a) => execFileSync(tool, a, { stdio: 'inherit' });
  if (!fs.existsSync(LIB)) {
    const list = fs.readdirSync(LAKE).filter(f => f.endsWith('.c'));
    for (const f of list) cc('cc', ['-O2', '-w', ...(RENAMED[f] || []).map(x => `-D${x}=lake_${x}`), '-c', path.join(LAKE, f), '-o', path.join(OBJ, f.replace(/c$/, 'o'))]);
    cc('ar', ['rcs', LIB, ...list.map(f => path.join(OBJ, f.replace(/c$/, 'o')))]);
  }
  const dsp = path.join(OBJ, 'dsp1.o'), tmp = `${exe}.${process.pid}`;
  cc('c++', ['-std=c++11', '-O2', '-w', '-I', path.join(SNES, 'dsp1'), '-I', __dirname, '-c', path.join(__dirname, 'dsp1.cpp'), '-o', dsp]);
  cc('cc', ['-std=gnu11', '-O2', '-Wall', '-Wextra', '-Wdouble-promotion', '-isystem', LAKE, '-I', __dirname, ...['cart1.c', 'sound1.c', ...files].map(f => path.join(__dirname, f)), dsp, LIB, ...flags, '-lm', '-o', tmp]);
  fs.renameSync(tmp, exe);   // whole, also when two run at once
  return exe;
}
module.exports = { build, SNES, ROM };
