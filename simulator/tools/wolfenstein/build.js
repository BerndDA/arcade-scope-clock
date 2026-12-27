// Builds Wolfenstein 3D (Intenseflow, build/wolf/intenseflow, unchanged) with our files around it: the engine once as a
// library. A few functions get other names in the build, so ours take their place: the frame, and SDL's clock or window.
const fs = require('fs'), path = require('path'), os = require('os'), { execFileSync } = require('child_process');
const ROOT = path.join(__dirname, '..', '..', '..'), WOLF = path.join(ROOT, 'build', 'wolf'), SRC = path.join(WOLF, 'intenseflow', 'src'), DATA = path.join(WOLF, 'data');
const DOOM = path.join(__dirname, '..', 'doom'), SCOPE = path.join(ROOT, 'firmware', 'common', 'scope');
const sdl = what => execFileSync('pkg-config', [what, 'sdl3']).toString().trim().split(/\s+/);
const NAMES = ['-DPROJECT_NAME="Intenseflow"', '-DPROJECT_VERSION="scope-clock"', '-DPROJECT_STRING="Intenseflow scope-clock"', '-DPROJECT_LOWERNAME="intenseflow"', '-DARTSEXTERN', '-DDEMOSEXTERN', '-DPLAYDEMOLIKEORIGINAL', '-DDEBUGKEYS'];
const LEAVE = /^wl_(atmos|cloudsky|dir3dspr|floorceiling|parallax|shade)\.cpp$/;   // features that are off
function build(name, file, extra, renames) {
  if (!fs.existsSync(SRC) || !fs.existsSync(path.join(DATA, 'VSWAP.WL1')) && !fs.existsSync(path.join(DATA, 'VSWAP.WL6'))) { console.error(`Wolfenstein is missing in ${WOLF}: make get`); process.exit(1); }
  const OBJ = path.join(WOLF, `obj-${name}`), LIB = path.join(OBJ, 'libwolf.a'), exe = path.join(OBJ, name), cflags = sdl('--cflags');
  fs.mkdirSync(OBJ, { recursive: true });
  const how = JSON.stringify([NAMES, renames]), note = path.join(OBJ, 'names.json');   // other names: the engine anew
  if (!fs.existsSync(LIB) || !fs.existsSync(note) || fs.readFileSync(note, 'utf8') !== how) {
    const list = [...fs.readdirSync(SRC).filter(f => /\.cpp$/.test(f) && !LEAVE.test(f)), 'opl3/opl3.c'];
    const lines = list.map(f => ['-O2', '-w', ...(f.endsWith('.cpp') ? ['-std=c++17'] : []), ...cflags, ...NAMES, '-I', SRC, '-I', path.join(SRC, 'opl3'), ...(renames.all || []), ...(renames[f] || []), '-c', path.join(SRC, f), '-o', path.join(OBJ, path.basename(f) + '.o')]);
    const quoted = lines.map(l => l.map(a => `'${a.replace(/'/g, `'\\''`)}'`).join(' ')).join('\n');
    execFileSync('sh', ['-c', `tr '\\n' '\\0' | xargs -0 -n 1 -P ${Math.max(2, os.cpus().length >> 1)} sh -c 'eval "cc $0"'`], { input: quoted, stdio: ['pipe', 'inherit', 'inherit'] });
    execFileSync('ar', ['rcs', LIB, ...list.map(f => path.join(OBJ, path.basename(f) + '.o'))]);
    fs.writeFileSync(note, how);
  }
  const warn = ['-O2', '-Wall', '-Wextra', '-Wdouble-promotion', '-Wno-unused-parameter'], inc = ['-I', __dirname, '-I', DOOM, '-I', SCOPE];
  const c = ['doomtext.c', ...extra].map(f => { const o = path.join(OBJ, f + '.o'); execFileSync('cc', ['-std=gnu99', ...warn, ...inc, '-c', path.join(DOOM, f), '-o', o], { stdio: 'inherit' }); return o; });
  execFileSync('c++', ['-std=c++17', ...warn, '-Wno-missing-field-initializers', '-Wno-c99-designator', ...NAMES, '-isystem', SRC, ...inc, ...cflags.map(f => f.replace(/^-I/, '-isystem')), ...[file, 'wolflines.cpp', 'wolftrace.cpp', 'wolfart.cpp', 'wolfscreen.cpp'].map(f => path.join(__dirname, f)), ...c, LIB, ...sdl('--libs'), '-lm', '-o', `${exe}.${process.pid}`], { stdio: 'inherit' });
  fs.renameSync(`${exe}.${process.pid}`, exe);   // whole, also when two run at once
  return exe;
}
const own = (...f) => f.map(n => `-D${n}=engine_${n}`);
const FRAME = { 'wl_draw.cpp': own('ThreeDRefresh'), 'wl_main.cpp': ['-Dmain=wolf_main'], 'id_ca.cpp': own('CA_CacheScreen'),   // the last three: wolfscreen.cpp
  'id_vh.cpp': own('VWB_DrawPropString', 'VWB_DrawPic', 'VWB_Hlin', 'VWB_Vlin', 'LatchDrawPic', 'LatchDrawPicScaledCoord') };
const BAR = own('VL_BarScaledCoord');
const host = () => build('wolf_host', 'wolf_host.cpp', [], { ...FRAME, 'id_vl.cpp': BAR, 'wl_main.cpp': ['-Dmain=wolf_main', '-DIN_Ack=wolf_ack', '-DPlayDemo=wolf_demo'], all: ['-DSDL_GetTicks=wolf_ticks', '-DSDL_Delay=wolf_delay', '-DSDL_RenderPresent=wolf_present'] });
const play = () => build('wolf_play', 'wolf_play.cpp', ['clock.c'], { ...FRAME, 'id_vl.cpp': [...BAR, '-DSDL_RenderPresent=wolf_present'], all: ['-DSDL_WaitEvent=wolf_wait', '-DSDL_Delay=wolf_delay'] });
// The Pico's data file, made in the original engine: firmware/wolfenstein/tools/pack.cpp
const pack = () => build('wolf_pack', '../../../firmware/wolfenstein/tools/pack.cpp', [], { ...FRAME, 'id_vl.cpp': BAR, 'wl_main.cpp': ['-Dmain=wolf_main', '-DIN_Ack=wolf_ack', '-DPlayDemo=wolf_pack'] });
if (require.main === module) play();
module.exports = { host, play, pack, WOLF, DATA };
