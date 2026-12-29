// Builds Jack in the Dark (FITD, build/jack/fitd, unchanged) with our files around it: the engine once as a library,
// without its own window, sound and graphics card (jacksys.cpp instead). Its three functions for texts get other names,
// so ours take their place.
const fs = require('fs'), path = require('path'), os = require('os'), { execFileSync } = require('child_process');
const ROOT = path.join(__dirname, '..', '..', '..'), JACK = path.join(ROOT, 'build', 'jack'), SRC = path.join(JACK, 'fitd', 'FitdLib'), DATA = path.join(JACK, 'data');
const DOOM = path.join(__dirname, '..', 'doom'), SCOPE = path.join(ROOT, 'firmware', 'common', 'scope'), STUB = path.join(__dirname, 'stub');
const LEAVE = /^(osystem.*|rendererBGFX|bgfxGlue|imguiBGFX|debugger|debugFont|input|threadCode)\.cpp$/;
const FLAGS = { 'aitdBox.cpp': ['-DAffBigCadre=engine_AffBigCadre'], 'sequence.cpp': ['-DplaySequence=engine_playSequence'], 'font.cpp': ['PrintFont', 'SelectedMessage', 'SimpleMessage'].map(n => `-D${n}=engine_${n}`),
  'hqr.cpp': ['-fno-inline'] };   // else clang leaves out HQR_Reset<sBody>, which floor.cpp wants
const sdl = what => execFileSync('pkg-config', [what, 'sdl3']).toString().trim().split(/\s+/).filter(Boolean);
function build(name, extra = [], window = false, main = path.join(__dirname, name + '.cpp'), more = []) {
  if (!fs.existsSync(SRC) || !fs.existsSync(path.join(DATA, 'PERE.PAK'))) { console.error(`Jack in the Dark is missing in ${JACK}: make get`); process.exit(1); }
  const OBJ = path.join(JACK, 'obj'), LIB = path.join(OBJ, 'libfitd.a'), exe = path.join(OBJ, name);
  fs.mkdirSync(OBJ, { recursive: true });
  if (!fs.existsSync(LIB) || fs.statSync(LIB).mtimeMs < fs.statSync(__filename).mtimeMs) {   // (its flags are here)
    const list = fs.readdirSync(SRC).filter(f => /\.cpp$/.test(f) && !LEAVE.test(f));
    const lines = list.map(f => ['-O2', '-w', '-Drand=jack_rand', '-std=c++20', '-I', STUB, '-I', SRC, ...(FLAGS[f] || []), '-c', path.join(SRC, f), '-o', path.join(OBJ, f + '.o')]);
    const quoted = lines.map(l => l.map(a => `'${a.replace(/'/g, `'\\''`)}'`).join(' ')).join('\n');
    execFileSync('sh', ['-c', `tr '\\n' '\\0' | xargs -0 -n 1 -P ${Math.max(2, os.cpus().length >> 1)} sh -c 'eval "c++ $0"'`], { input: quoted, stdio: ['pipe', 'inherit', 'inherit'] });
    execFileSync('ar', ['rcs', LIB, ...list.map(f => path.join(OBJ, f + '.o'))]);
  }
  const warn = ['-O2', '-Wall', '-Wextra', '-Wdouble-promotion', '-Wno-unused-parameter'], inc = ['-I', __dirname, '-I', DOOM, '-I', SCOPE];
  const c = ['doomtext.c', ...extra].map(f => { const o = path.join(OBJ, f + '.o'); execFileSync('cc', ['-std=gnu99', ...warn, ...inc, '-c', path.join(DOOM, f), '-o', o], { stdio: 'inherit' }); return o; });
  // Each file for itself: the window's sees the real SDL, the others the empty one in stub
  const own = [main, 'jacksys.cpp', 'jackseen.cpp', 'jacklines.cpp', 'jackfly.cpp', 'jackdemo.cpp', 'jackfly_make.cpp', 'jackroom.cpp', 'jacktrace.cpp', 'jackart.cpp'].map((f, i) => { const o = path.join(OBJ, path.basename(f) + (more.length ? `.${name}.o` : '.o')), real = window && !i; execFileSync('c++', ['-std=c++20', ...warn, ...more, ...inc, ...(real ? sdl('--cflags').map(a => a.replace(/^-I/, '-isystem')) : ['-isystem', STUB, '-isystem', SRC]), '-c', path.resolve(__dirname, f), '-o', o], { stdio: 'inherit' }); return o; });
  execFileSync('c++', [...own, ...c, LIB, ...(window ? sdl('--libs') : []), '-lz', '-lm', '-o', `${exe}.${process.pid}`], { stdio: 'inherit' });
  fs.renameSync(`${exe}.${process.pid}`, exe);   // whole, also when two run at once
  return exe;
}
const host = () => build('jack_host'), coarse = () => build('jack_host1', [], false, path.join(__dirname, 'jack_host.cpp'), ['-DJACK_FINE=1']), play = () => build('jack_play', ['clock.c'], true);
if (require.main === module) play();
// coarse: with the Pico's buffer, pack: its data (firmware/jack)
const pack = () => build('jack_pack', [], false, path.join(ROOT, 'firmware', 'jack', 'tools', 'pack.cpp'));
// song: the game's song by the engine's own chip, to compare (firmware/jack)
const song = () => build('jack_song', [], false, path.join(ROOT, 'firmware', 'jack', 'test', 'song.cpp'));
module.exports = { host, coarse, pack, song, play, JACK, DATA };
