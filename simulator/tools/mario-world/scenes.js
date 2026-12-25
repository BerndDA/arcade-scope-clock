// The ways to Super Mario World's scenes, by name: [frames, [those to look at], keys] for smw_host.c, counted from where
// the map waits after a new game's first message
// A level by its number on the maps ($01 to $24 the main map's, $25 to $5C the others'): the hero put there, then in
const MAP = 1944, START = ['600:S', '610:-', '700:B', '710:-', '800:B', '810:-', '1200:B', '1210:-', '1700:B', '1710:-'];   // as smw_host.c
const enter = n => [`1@${n.toString(16)}`, '6:B', '16:-'];
const level = (n, frames, shots, ...keys) => [frames, shots, [...enter(n), ...keys]];
const move = ['215:r', '260:rY', '340:lY', '352:-', '370:u', '385:-', '390:d', '405:-', '410:B', '440:-', '480:A', '510:-', '530:rY', '600:rYB', '640:rYd', '660:-'];
const SCENES = {
  '0title': [1700, [200, 600, 1000, 1500], []],
  '0files': [1240, [690, 780, 1190], ['600:S', '610:-', '700:B', '710:-', '800:B', '810:-']],
  map: [60, [20], []],
  yoshi: [500, [250, 400], ['100:r', '110:-', ...enter(0x28)]],
  big: level(0x15, 720, [250, 300, 344, 400, 430, 500, 580, 620], '205=19,1', ...move),
  cape: level(0x15, 720, [250, 300, 450, 620], '205=19,2', ...move),
  message: [500, [450], ['100:r', '110:-', ...enter(0x28), '205:r']],
  yi1: level(0x29, 700, [210, 700], '215+3'),
  yi2: level(0x2A, 700, [450, 700], '215+3'),
  donut2: level(0x09, 1200, [450, 1100], '205=19,2', '215+3'),
  underwater: level(0x0A, 700, [300, 700], '215+3'),
  tide: level(0x02, 460, [420], '205=19,2', '230+3'),
  ropes: level(0x0F, 900, [420, 880], '205=19,2', '230+3'),
  castle: level(0x25, 1500, [400, 700, 1480], '205=19,2', '600+2'),
  castle2: level(0x07, 1200, [700, 1100], '205=19,2', '600+2'),
  ghosts: level(0x04, 1200, [400, 700], '205=19,2', '600+2'),
  ghosts2: level(0x13, 1120, [700, 1100], '205=19,2', '600+2'),
  wendy: level(0x1A, 1500, [700, 1480], '205=19,2', '600+2'),
};
module.exports = { START, MAP, SCENES, enter, level };
// Every level of the maps, for `make check`: flown through
module.exports.ALL = Object.fromEntries(Array.from({ length: 0x5C }, (_, i) => ['L' + (i + 1).toString(16).padStart(2, '0'), level(i + 1, 1100, [], '205=19,2', '230+3')]));
