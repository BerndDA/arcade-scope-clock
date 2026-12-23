// The ways to Super Mario Kart's scenes: the keys from switching it on (smk_host.c's: FRAME:BUTTONS, FRAME=ADDRESS,BYTE;
// 1kC1,84: kart k is in its last lap, so a race ends at the line). For the stills (menus.js) and `make play SCENE=...`
const tap = (k, from, step, n) => Array.from({ length: n }, (_, i) => [`${from + step * i}:${k}`, `${from + step * i + 8}:-`]).flat();
const every = (from, step, to, f) => Array.from({ length: Math.ceil((to - from) / step) }, (_, i) => f(from + step * i)).flat();
const race = ['485:u', '490:-', ...tap('B', 420, 90, 13)];   // one player, GP, 50cc, Mario, the Mushroom Cup
const last = (n, at) => Array.from({ length: n }, (_, k) => `${at}=1${k}C1,84`);
const trial = ['420:B', '428:-', '485:u', '490:-', '510:B', '518:-', '580:d', '585:-', '620:B', '628:-', '720:B', '728:-'];
const RUNS = {
  gp: { keys: [...race, '1700:B', ...last(3, 1760), '2900:-', ...tap('B', 3500, 500, 1)], frames: [340, 600, 760, 980, 1100, 1240, 1400, 1760, 1900, 2200, 2500, 3300, 3700] },
  two: { keys: ['480:B', '485:-', '560:B', '565:-', '640:B', '645:-', '720:d', '725:-', '760:B', '765:-', '850:B', '855:-', '1000:r', '1005:-', '1100:B', '1105:-'], frames: [740, 1160] },
  trial: { keys: [...trial, ...tap('B', 820, 90, 6), '1700:B', '1760=10C1,84', '2400:-', '2600:B', '2610:-'], frames: [1140, 1200, 2520, 2700] },
  courses: { keys: [...trial, ...tap('B', 820, 90, 3), ...tap('d', 1180, 60, 4)], frames: [1230, 1410] },
  pause: { keys: [...race, '1700:B', '1860:BS', '1866:-', '2100:d', '2110:-', '2200:B', '2210:-', '2400:S', '2406:-'], frames: [2430] },
  lost: { keys: [...race, '1700:-', ...last(8, 1760).slice(1), '2300=10C1,84', '2310:B', '2700:-'], frames: [2900, 3300] },
  cup: { keys: [...race, '1700:B', ...every(1760, 40, 14000, t => [`${t}=10C1,84`]), ...every(2900, 120, 14000, t => [`${t}:-`, `${t + 6}:B`])], frames: [11780, 12020, 12200, 12500, 12700] },
};
// By name: the way and the frame
const SCENES = {
  title: ['gp', 240], menu: ['two', 740], driver: ['gp', 880], twoplayers: ['two', 1010], cup: ['gp', 1200], start: ['gp', 1600],
  finish: ['gp', 2050], results: ['gp', 2600], standings: ['gp', 3512], podium: ['cup', 11640], courses: ['courses', 1080],
  record: ['trial', 2100], giveup: ['pause', 2410], rankedout: ['lost', 2560],
};
module.exports = { RUNS, SCENES };
