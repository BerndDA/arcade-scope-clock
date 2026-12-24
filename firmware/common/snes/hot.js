// Which instructions stay in the Pico's RAM: hot65.txt and hotspc.txt, from the game's runs (make hot): of each run the
// ones used most, until the others are less than SHARE of all. Of another game: hot.js COUNT ROM IPL SCENES OUT-DIR
const fs = require('fs'), path = require('path');
const { promisify } = require('util');
const run = promisify(require('child_process').execFile);
const [count, rom, ipl, scenes, out = __dirname] = process.argv.slice(2);
const { RUNS, SCENES } = require(scenes ? path.resolve(scenes) : '../../../simulator/tools/mario-kart/scenes.js');
const SHARE = 0.002;
const jobs = RUNS ? [[3000, []], ...Object.values(RUNS).map(r => [Math.max(...r.frames), r.keys])] : Object.values(SCENES).map(([keys, frames]) => [Math.max(...frames), keys]);
(async () => {
  const hot = [new Set(), new Set()], all = [new Set(), new Set()];
  const outs = await Promise.all(jobs.map(([n, keys]) => run(count, [rom, ipl, n, ...keys], { maxBuffer: 1e7 })));
  for (const { stdout } of outs) {
    const list = stdout.trim().split('\n').map(l => l.split(' ')).map(([k, n]) => [k, +n]);
    for (const spc of [0, 1]) {
      const l = list.filter(([k]) => (k.length === 2) === !!spc).sort((a, b) => b[1] - a[1]);
      const sum = l.reduce((s, [, n]) => s + n, 0);
      let left = sum;
      for (const [k, n] of l) { all[spc].add(k); if (left > sum * SHARE) hot[spc].add(k); left -= n; }
    }
  }
  ['hot65.txt', 'hotspc.txt'].forEach((f, i) => {
    const s = [...hot[i]].sort();
    fs.writeFileSync(path.join(out, f), s.join(' ').replace(/(.{1,110})(?: |$)/g, '$1\n'));
    console.log(`${f}: ${s.length} of ${all[i].size} used`);
  });
})();
