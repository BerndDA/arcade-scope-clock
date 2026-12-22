// The race's sound as WAVs, the SNES' own and the SID's: node sound.js [NAME [FRAMES [FROM [keys...]]]]
// build/snes/sound/NAME-snes.wav, -sid.wav, -ab.wav (one and the other, 4 s each); keys as for the stills
const path = require('path'), fs = require('fs'), { execFileSync } = require('child_process');
const { build, SNES, ROM } = require('./build');
const [name = 'race', frames = 5400, from = 2200, ...more] = process.argv.slice(2), out = path.join(SNES, 'sound', name);
const menus = ['485:u', '490:-', ...Array.from({ length: 13 }, (_, i) => [`${420 + 90 * i}:B`, `${428 + 90 * i}:-`]).flat()];
const drive = ['2300:B', '2600:Bl', '2640:B', '2800:BR', '2806:BRr', '2900:B', '3300:-', '3500:B', '3900:Br', '4000:B', '4300:Bl', '4500:B'];
fs.mkdirSync(path.dirname(out), { recursive: true });
execFileSync(build('sound_host', ['sound_host.c', 'smksid.c']), [ROM, frames, from, out, ...(name === 'title' ? [] : menus), ...(more.length ? more : name === 'title' ? [] : drive)], { stdio: ['ignore', 'ignore', 'inherit'] });
execFileSync('node', [path.join(__dirname, '../../../firmware/common/gameboy/test/sound.js'), out, '8580']);
fs.renameSync(out + '-gb.wav', out + '-snes.wav');
console.log(out + '-snes.wav, -sid.wav, -ab.wav');
