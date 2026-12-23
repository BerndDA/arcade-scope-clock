// The Pico's sound on the Mac beside the one made from LakeSnes (node sound.js in simulator/tools/mario-kart), over the
// title and the first race: the same notes at the same time? (make check). The writes: build/kart/sound; WAV=1: heard
const fs = require('fs'), path = require('path'), { execFileSync, execFile } = require('child_process');
const run = require('util').promisify(execFile);
const H = path.join(__dirname, '..', 'build-host'), ROOT = path.join(__dirname, '..', '..', '..'), OUT = path.join(ROOT, 'build/kart/sound'), TOOL = path.join(ROOT, 'simulator/tools/mario-kart');
const menus = ['485:u', '490:-', ...Array.from({ length: 13 }, (_, i) => [`${420 + 90 * i}:B`, `${428 + 90 * i}:-`]).flat()];
const RUNS = { title: [1500, 200, []], race: [5400, 2200, [...menus, '2300:B', '2600:Bl', '2640:B', '2800:BR', '2806:BRr', '2900:B', '3300:-', '3500:B', '3900:Br', '4000:B', '4300:Bl', '4500:B']] };
// the notes: when a voice's gate goes on, its frequency then
const notes = file => {
  const reg = new Uint8Array(32), l = [];
  for (const s of fs.readFileSync(file, 'utf8').trim().split('\n')) {
    const [t, r, v] = s.split(' ').map(Number), k = Math.floor(r / 7);
    if (r < 21 && r % 7 === 4 && v & 1 && !(reg[r] & 1)) l.push({ t: t / 1e6, k, hz: (reg[7 * k] | reg[7 * k + 1] << 8) / 16.777, wave: v & 0xF0 });
    reg[r] = v;
  }
  return l;
};
fs.mkdirSync(OUT, { recursive: true });
Promise.all(Object.entries(RUNS).map(async ([name, [frames, from, keys]]) => {
  const ours = path.join(OUT, name), theirs = path.join(ROOT, 'build/snes/sound', name);
  await Promise.all([run(path.join(H, 'sound'), [path.join(H, 'kart.sfc'), path.join(H, 'ipl.bin'), frames, from, ours, ...keys]),
    run('node', ['sound.js', name, frames, from, ...keys], { cwd: TOOL })]);
  // our console loads a little faster, so a race begins some frames apart: the shift with the most in common
  // (theirs has the chip's 32,040 samples a second, ours 534 a frame)
  const a = notes(theirs + '.sid').map(n => ({ ...n, t: n.t * 32040 / (534 / 0.016639) })), b = notes(ours + '.sid');
  const match = shift => {
    const used = new Set(), by = [0, 0, 0];
    let from = 0, off = 0;
    for (const n of a) {
      const t = n.t + shift;
      while (from < b.length && b[from].t < t - 0.04) from++;
      let best = -1;
      for (let i = from; i < b.length && b[i].t < t + 0.04; i++) {
        const m = b[i];
        if (!used.has(i) && m.k === n.k && m.wave === n.wave && Math.abs(m.hz / n.hz - 1) < 0.03 && (best < 0 || Math.abs(m.t - t) < Math.abs(b[best].t - t))) best = i;
      }
      if (best >= 0) { used.add(best); by[n.k]++; off += Math.abs(b[best].t - t); }
    }
    return { shift, by, same: used.size, off: off / used.size };
  };
  let best = { same: 0 };
  for (let s = -1; s <= 1; s += 0.005) { const m = match(s); if (m.same > best.same) best = m; }
  const part = best.same / Math.max(a.length, b.length), of = k => `${best.by[k]} of ${a.filter(n => n.k === k).length}`;
  console.log(`sound, ${name}: ${a.length} notes from LakeSnes, ${b.length} from our console, ${(100 * part).toFixed(1)} % the same (bass ${of(0)}, melody ${of(1)}, the rest ${of(2)}), ${(1000 * best.off).toFixed(1)} ms apart on average, shifted by ${Math.round(1000 * best.shift)} ms`);
  // (the third voice's notes take turns, so what is struck when depends on the start)
  const main = (best.by[0] + best.by[1]) / Math.max(...[a, b].map(l => l.filter(n => n.k < 2).length));
  if (main < 0.9) { console.log('  too few'); process.exitCode = 1; }
  if (process.env.WAV) {
    fs.copyFileSync(theirs + '.raw', ours + '.raw');
    execFileSync('node', [path.join(ROOT, 'firmware/common/gameboy/test/sound.js'), ours, '8580']);
    fs.renameSync(ours + '-gb.wav', ours + '-snes.wav');
  }
})).catch(e => { console.error(e); process.exitCode = 1; });
