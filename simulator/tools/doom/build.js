// Builds Doom (doomgeneric, build/doom/doomgeneric, unchanged) with our files around it: the engine once as a library
const fs = require('fs'), path = require('path'), os = require('os'), { execFileSync } = require('child_process');
const DOOM = path.join(__dirname, '..', '..', '..', 'build', 'doom'), SRC = path.join(DOOM, 'doomgeneric', 'doomgeneric'), WAD = path.join(DOOM, 'wad', 'doom1.wad');
const SCOPE = path.join(__dirname, '..', '..', '..', 'firmware', 'common', 'scope');   // the clock's font
const FLAGS = ['-O2', '-w', '-DNORMALUNIX', '-D_DEFAULT_SOURCE'];
function build(name, files, sound = false) {   // sound: Doom's own, by SDL2 and SDL2_mixer (Homebrew)
  const sdl = c => sound ? execFileSync('sdl2-config', [c]).toString().trim().split(/\s+/) : [];
  const flags = sound ? [...sdl('--cflags'), '-DFEATURE_SOUND'] : [];
  if (!fs.existsSync(SRC) || !fs.existsSync(WAD)) { console.error(`Doom is missing in ${DOOM}: README.md says where from`); process.exit(1); }
  const OBJ = path.join(DOOM, sound ? 'obj-sound' : 'obj'), LIB = path.join(OBJ, 'libdoom.a'), exe = path.join(OBJ, name);
  fs.mkdirSync(OBJ, { recursive: true });
  if (!fs.existsSync(LIB)) {
    const list = fs.readFileSync(path.join(SRC, 'Makefile'), 'utf8').match(/^SRC_DOOM = (.*)$/m)[1].split(/\s+/).filter(o => o && o !== 'doomgeneric_xlib.o').map(o => o.replace(/\.o$/, '.c'))
      .concat(sound ? ['mus2mid.c', 'i_sdlmusic.c', 'i_sdlsound.c'] : []);
    execFileSync('xargs', ['-n', '4', '-P', String(Math.max(2, os.cpus().length >> 1)), 'cc', ...FLAGS, ...flags, '-c'], { cwd: OBJ, input: list.map(f => path.join(SRC, f)).join('\n'), stdio: ['pipe', 'inherit', 'inherit'] });
    execFileSync('ar', ['rcs', LIB, ...list.map(f => path.join(OBJ, f.replace(/\.c$/, '.o')))]);
  }
  execFileSync('cc', ['-std=gnu99', '-O2', '-Wall', '-Wextra', '-Wdouble-promotion', '-Wno-unused-parameter', '-DNORMALUNIX', '-isystem', SRC, '-I', SCOPE, ...flags, ...[...files, 'doomlines.c', 'doomtrace.c', 'doommap.c', 'doomscreen.c', 'doomtext.c'].map(f => path.join(__dirname, f)), LIB, ...(sound ? [...sdl('--libs'), '-lSDL2_mixer'] : []), '-lm', '-o', `${exe}.${process.pid}`], { stdio: 'inherit' });
  fs.renameSync(`${exe}.${process.pid}`, exe);   // whole, also when two run at once
  return exe;
}
if (require.main === module) build('doom_play', ['doom_play.c', 'clock.c'], true);
module.exports = { build, DOOM, SRC, WAD };
