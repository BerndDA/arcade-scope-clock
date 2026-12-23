// A still of each of the twenty tracks, on the Mac: build/kart/stills/tracks (make check)
const path = require('path'), run = require('util').promisify(require('child_process').execFile);
const H = path.join(__dirname, '..', 'build-host'), OUT = path.join(__dirname, '..', '..', '..', 'build', 'kart', 'stills', 'tracks');
const kinds = require('fs').readFileSync(path.join(H, 'kart.sfc')).subarray(0x1EC2F, 0x1EC2F + 20);
const taps = Array.from({ length: 13 }, (_, i) => [`${420 + 90 * i}:B`, `${428 + 90 * i}:-`]).flat();
const go = async k => {
  const pokes = Array.from({ length: 150 }, (_, i) => [`${1240 + i}=124,${k.toString(16)}`, `${1240 + i}=126,${kinds[k].toString(16)}`]).flat(), file = path.join(H, `track-${k}.bin`);
  const a = await run(path.join(H, 'scene'), [...['kart.sfc', 'ipl.bin', 'tracks.bin'].map(f => path.join(H, f)), file, process.env.WIDE ? '1' : '0', '1650', '2150', '--', '485:u', '490:-', ...taps, ...pokes, '1960:B']);
  await run('node', [path.join(__dirname, 'still.js'), file, path.join(OUT, String(k)), ...(process.env.WIDE ? ['--scope'] : [])]);
  return `track ${String.fromCharCode(65 + k)}: ${a.stdout.trim().replace(/\n/g, ' | ')}`;
};
(async () => { for (let k = 0; k < 20; k += 7) console.log((await Promise.all([...Array(7).keys()].map(i => k + i).filter(i => i < 20).map(go))).join('\n')); })().catch(e => { console.error(e); process.exitCode = 1; });
