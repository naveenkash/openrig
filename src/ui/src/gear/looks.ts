// How each gear model is drawn. All designs are OpenRig's own: colours,
// materials and shapes only, no copies of real products.
import type { Category } from '../bridge/types';
import type { KnobStyle } from '../components/Knob';

export type Shape = 'pedal' | 'amp' | 'cab' | 'rack';
export type PanelFinish = 'gold' | 'silver' | 'black' | 'red' | 'display';
// Rack faceplates: brushed steel, black anodised, coloured anodised,
// painted cream, hammertone, or dark glass with digital readouts.
export type RackFace = 'steel' | 'black' | 'anodised' | 'cream' | 'hammertone' | 'glass';

export interface Look {
  shape: Shape;
  body: string; // enclosure paint, or tolex colour for amps and cabs
  ink: string; // printing on the panel
  accent: string; // LEDs, logo, stripes
  knob: KnobStyle;
  finish?: 'metal' | 'tolex' | 'matte' | 'sparkle' | 'gloss';
  panel?: PanelFinish; // amp control panel
  piping?: string; // amp and cab piping
  grille?: string; // grille cloth tint
  logo?: 'script' | 'block' | 'stencil';
  // An amp drawn as the whole combo, its panel along the top and its badge at the corner of the cloth below:
  // how tall that cloth is (`cloth`, below).
  combo?: number;
  // An amp panel printed in boxed sections: each one's heading and how many dials it holds, left to right.
  sections?: [string, number][];
  // Those sections printed as channels in one row: each one's two sockets with its name under them, then its
  // controls with their names below, and a line between one channel and the next.
  channels?: boolean;
  // Its knobs have a numbered skirt, and no numbers are printed on the panel.
  skirt?: boolean;
  // Its only light or switch on the front is a jewel lamp: the mains switch is round the back.
  lamp?: boolean;
  trim?: 'pinstripe' | 'band'; // pedal paintwork: a line round the face, or the name on a painted band
  face?: RackFace;
  sliders?: boolean; // a graphic EQ: sliders on their sides instead of knobs
}

// A black panel printed in channels, with numbered knobs and a pilot lamp: three combos share it.
const numberedKnobCombo: Partial<Look> = { channels: true, skirt: true, lamp: true, panel: 'black', knob: 'amp', ink: '#e9eef2', logo: 'script' };

const ampLooks: Record<string, Partial<Look>> = {
  'amp.clearwater': {
    body: '#1b1b1d',
    panel: 'silver',
    piping: '#c9ccd1',
    grille: '#70757c',
    knob: 'cream',
    accent: '#8fd0ff',
    ink: '#1b1d22',
    logo: 'script',
  },
  'amp.amberline': { body: '#5b3b22', panel: 'gold', piping: '#efe3c6', grille: '#b49d74', knob: 'gold', accent: '#f2c14e', ink: '#2a1c0c', logo: 'script' },
  'amp.redline': { body: '#19191a', panel: 'red', piping: '#d6d6d6', grille: '#2c2c2e', knob: 'chrome', accent: '#ff4b3e', ink: '#fff4f0', logo: 'block' },
  'amp.ironclad': { body: '#2a2c30', panel: 'black', piping: '#8a8f96', grille: '#19191b', knob: 'chrome', accent: '#ff2b2b', ink: '#e8e8e8', logo: 'stencil' },
  'amp.deepwell': { body: '#1e2a37', panel: 'silver', piping: '#dfe4ea', grille: '#5b6570', knob: 'pedal', accent: '#4fc3f7', ink: '#141820', logo: 'block' },
  'amp.silverbell': {
    ...numberedKnobCombo,
    sections: [
      ['Normal', 5],
      ['Vibrato', 8],
    ],
    body: '#2b2d31',
    piping: '#dfe3e8',
    grille: '#5f666e',
    accent: '#6fc3ff',
  },
  'amp.glasswing': { body: '#3c4650', panel: 'silver', piping: '#c5ccd4', grille: '#2b3036', knob: 'chrome', accent: '#8ff0e8', ink: '#12161a', logo: 'block' },
  'amp.hearthlight': { body: '#c39a5a', panel: 'gold', piping: '#7a4a22', grille: '#7a5a38', knob: 'gold', accent: '#ffb347', ink: '#2a1c0c', logo: 'script' },
  'amp.chimewood': {
    body: '#1d2a24',
    panel: 'red',
    piping: '#d8b56a',
    grille: '#6e5337',
    knob: 'amp',
    accent: '#ffdf8a',
    ink: '#fff2dc',
    logo: 'script',
    sections: [
      ['Vibrato', 2],
      ['Volume', 3],
      ['Tone', 3],
    ],
  },
  'amp.bramble': { body: '#c8a566', panel: 'silver', piping: '#6a4425', grille: '#8f6b43', knob: 'chrome', accent: '#ff8a3c', ink: '#20180d', logo: 'script' },
  'amp.foxglove': { body: '#18181a', panel: 'gold', piping: '#f0e6cc', grille: '#8f866e', knob: 'gold', accent: '#ff7a3c', ink: '#1c140a', logo: 'script' },
  'amp.rustwater': { body: '#8a3d1c', panel: 'black', piping: '#e0c9a0', grille: '#3a2c22', knob: 'cream', accent: '#ffb84d', ink: '#f6e7cc', logo: 'stencil' },
  'amp.littleember': { body: '#6d1f1f', panel: 'black', piping: '#d9b38c', grille: '#4a3a2e', knob: 'amp', accent: '#ff5a3c', ink: '#f3e2cf', logo: 'script' },
  'amp.nightjar': { body: '#141a24', panel: 'black', piping: '#9fb0c4', grille: '#20262e', knob: 'chrome', accent: '#5fa8ff', ink: '#e6eefa', logo: 'block' },
  'amp.stormglass': { body: '#2d3a33', panel: 'gold', piping: '#c9d6cc', grille: '#39423c', knob: 'cream', accent: '#7ee0a6', ink: '#1a1a10', logo: 'script' },
  'amp.blackthorn': {
    body: '#0f0f10',
    panel: 'silver',
    piping: '#6f747b',
    grille: '#141415',
    knob: 'chrome',
    accent: '#ff4b3e',
    ink: '#101113',
    logo: 'stencil',
  },
  'amp.sawtooth': {
    body: '#23262b',
    panel: 'silver',
    piping: '#ffcf4a',
    grille: '#17191c',
    knob: 'chrome',
    accent: '#ffcf4a',
    ink: '#121316',
    logo: 'stencil',
  },
  'amp.evensong': { body: '#4a2f1c', panel: 'black', piping: '#d8b88a', grille: '#2c221a', knob: 'amp', accent: '#ffd98a', ink: '#f2e6d2', logo: 'script' },
  'amp.undertow': { body: '#23303a', panel: 'silver', piping: '#aeb8c1', grille: '#55606a', knob: 'cream', accent: '#9fd8ff', ink: '#14191e', logo: 'script' },
  'amp.groundswell': {
    body: '#17191c',
    panel: 'silver',
    piping: '#c9ced5',
    grille: '#3b4048',
    knob: 'chrome',
    accent: '#5fb0ff',
    ink: '#111419',
    logo: 'block',
  },
  'amp.longwave': { body: '#30343a', panel: 'black', piping: '#6fd0c8', grille: '#1e2125', knob: 'pedal', accent: '#4fe0c4', ink: '#e4f6f3', logo: 'block' },
  'amp.porchlight': {
    ...numberedKnobCombo,
    sections: [
      ['Normal', 3],
      ['Vibrato', 6],
    ],
    body: '#23272b',
    piping: '#b9c0c7',
    grille: '#4f5963',
    accent: '#ffcf7a',
  },
  'amp.lamplight': {
    ...numberedKnobCombo,
    sections: [['Instruments', 6]],
    body: '#1b1c1e',
    piping: '#c9ced3',
    grille: '#9a9d98',
    accent: '#ff3b30',
  },
  'amp.highmoor': { body: '#20242c', panel: 'silver', piping: '#f1f1ec', grille: '#59564e', knob: 'pedal', accent: '#ff5a3c', ink: '#14171b', logo: 'block' },
  'amp.haystack': { body: '#cfa964', panel: 'red', piping: '#5c3a1e', grille: '#6a4a2c', knob: 'cream', accent: '#ffb347', ink: '#fff2dc', logo: 'script' },
  'amp.larkspur': { body: '#3d3f73', panel: 'silver', piping: '#e6dcc0', grille: '#5f573f', knob: 'amp', accent: '#c9b6ff', ink: '#17182b', logo: 'script' },
  'amp.quickthorn': { body: '#6b5a2e', panel: 'black', piping: '#e2cf97', grille: '#3b3423', knob: 'amp', accent: '#b8f04a', ink: '#f4ecd2', logo: 'script' },
  'amp.dustbowl': { body: '#8b3a34', panel: 'silver', piping: '#ece4d2', grille: '#544c40', knob: 'cream', accent: '#6fd0c8', ink: '#221614', logo: 'block' },
  'amp.tarpit': { body: '#2b2118', panel: 'black', piping: '#9b7f55', grille: '#1c1712', knob: 'cream', accent: '#ff8a1f', ink: '#f3e4c8', logo: 'stencil' },
  'amp.skylark': { body: '#5a2036', panel: 'black', piping: '#d9c7ce', grille: '#241a1e', knob: 'chrome', accent: '#ff7aa8', ink: '#fbe9ef', logo: 'script' },
  'amp.thornback': { body: '#121314', panel: 'black', piping: '#d6d6d6', grille: '#232325', knob: 'pedal', accent: '#9fe870', ink: '#e6f2de', logo: 'stencil' },
  'amp.goldfinch': { body: '#b08f4a', panel: 'silver', piping: '#f4ead0', grille: '#6d5a34', knob: 'cream', accent: '#ffd24d', ink: '#221a0a', logo: 'script' },
  'amp.cinderblock': {
    body: '#5b5f64',
    panel: 'black',
    piping: '#c3c7cc',
    grille: '#1d1f21',
    knob: 'rack',
    accent: '#ff3b30',
    ink: '#eceff2',
    logo: 'stencil',
  },
  'amp.foghorn': { body: '#1c3f63', panel: 'silver', piping: '#c7d3de', grille: '#2b3640', knob: 'chrome', accent: '#6fc3ff', ink: '#0f1a26', logo: 'block' },
  'amp.switchback': { body: '#1c1d20', panel: 'red', piping: '#ff6a3c', grille: '#26282b', knob: 'pedal', accent: '#ffb84d', ink: '#fff1e8', logo: 'block' },
  nam: {
    shape: 'amp',
    body: '#17191d',
    panel: 'display',
    piping: '#2ec4b6',
    grille: '#222428',
    ink: '#e8e2d0',
    accent: '#2ec4b6',
    knob: 'chrome',
    logo: 'block',
  },
};

const cabLooks: Record<string, Partial<Look>> = {
  'cab.open112': { body: '#1b1b1d', grille: '#70757c', piping: '#c9ccd1', accent: '#8fd0ff', logo: 'script' },
  'cab.studio212': { body: '#222224', grille: '#2c2c2e', piping: '#bfbfbf', accent: '#d0d0d0', logo: 'block' },
  'cab.vintage412': { body: '#5b3b22', grille: '#b49d74', piping: '#efe3c6', accent: '#f2c14e', logo: 'script' },
  'cab.modern412': { body: '#2a2c30', grille: '#19191b', piping: '#8a8f96', accent: '#ff2b2b', logo: 'stencil' },
  'cab.bass410': { body: '#1e2a37', grille: '#5b6570', piping: '#dfe4ea', accent: '#4fc3f7', logo: 'block' },
  'cab.bass115': { body: '#1e2a37', grille: '#47505a', piping: '#dfe4ea', accent: '#4fc3f7', logo: 'block' },
  'cab.closed112': { body: '#26282c', grille: '#33363b', piping: '#9aa0a8', accent: '#8fd0ff', logo: 'block' },
  'cab.mini106': { body: '#8c2f2a', grille: '#c9b48a', piping: '#f0e2c0', accent: '#ffd98a', logo: 'script' },
  'cab.practice108': { body: '#6d1f1f', grille: '#4a3a2e', piping: '#d9b38c', accent: '#ff5a3c', logo: 'script' },
  'cab.combo110': { body: '#c39a5a', grille: '#7a5a38', piping: '#7a4a22', accent: '#ffb347', logo: 'script' },
  'cab.open212': { body: '#2b2d31', grille: '#8d949c', piping: '#dfe3e8', accent: '#6fc3ff', logo: 'script' },
  'cab.chime212': { body: '#1d2a24', grille: '#6e5337', piping: '#d8b56a', accent: '#ffdf8a', logo: 'script' },
  'cab.open210': { body: '#3a4a3f', grille: '#b8b094', piping: '#e6dfc4', accent: '#a8e0b0', logo: 'script' },
  'cab.open310': { body: '#7a5230', grille: '#a58b62', piping: '#f0ddb4', accent: '#ffc46b', logo: 'script' },
  'cab.open410': { body: '#c8a566', grille: '#8f6b43', piping: '#6a4425', accent: '#ff8a3c', logo: 'script' },
  'cab.slant412': { body: '#8a3d1c', grille: '#3a2c22', piping: '#e0c9a0', accent: '#ffb84d', logo: 'stencil' },
  'cab.oversize412': { body: '#0f0f10', grille: '#1a1a1c', piping: '#6f747b', accent: '#ff4b3e', logo: 'stencil' },
  'cab.open115': { body: '#2f2a26', grille: '#8b8272', piping: '#d9cdb4', accent: '#ffcf8a', logo: 'script' },
  'cab.bass810': { body: '#17191c', grille: '#3b4048', piping: '#c9ced5', accent: '#5fb0ff', logo: 'block' },
  'cab.bass212': { body: '#30343a', grille: '#1e2125', piping: '#6fd0c8', accent: '#4fe0c4', logo: 'block' },
  'cab.bass215': { body: '#23303a', grille: '#7d868e', piping: '#aeb8c1', accent: '#9fd8ff', logo: 'script' },
  'cab.bass118': { body: '#1b1f24', grille: '#2a2f35', piping: '#8d97a3', accent: '#7fa8ff', logo: 'block' },
  'cab.tweed112': { body: '#cfa964', grille: '#6a4a2c', piping: '#5c3a1e', accent: '#ffb347', logo: 'script' },
  'cab.heavy212': { body: '#5a2036', grille: '#2a2023', piping: '#d9c7ce', accent: '#ff7aa8', logo: 'script' },
  'cab.stage412': { body: '#20242c', grille: '#59564e', piping: '#f1f1ec', accent: '#ff5a3c', logo: 'block' },
  'cab.bright412': { body: '#121314', grille: '#232325', piping: '#d6d6d6', accent: '#9fe870', logo: 'stencil' },
  'cab.bass210': { body: '#1c1d20', grille: '#26282b', piping: '#ff6a3c', accent: '#ffb84d', logo: 'block' },
  'cab.horn118': { body: '#1c3f63', grille: '#2b3640', piping: '#c7d3de', accent: '#6fc3ff', logo: 'block' },
  ircab: { shape: 'cab', body: '#24211e', grille: '#3b352c', piping: '#c9a227', accent: '#c9a227', logo: 'block' },
};

const stompLooks: Record<string, Partial<Look>> = {
  gate: { body: '#3b3f46', ink: '#e9edf2', accent: '#43d17a', knob: 'pedal', finish: 'metal', logo: 'stencil', trim: 'pinstripe' },
  compressor: { body: '#1f63a8', ink: '#f2f6fb', accent: '#ff5b4f', knob: 'chrome', finish: 'gloss', logo: 'block', trim: 'band' },
  overdrive: { body: '#d9a92f', ink: '#1f1a0e', accent: '#ff3b30', knob: 'pedal', finish: 'gloss', logo: 'block', trim: 'pinstripe' },
  eq5: { body: '#d7dbe0', ink: '#1d2024', accent: '#ff3b30', knob: 'pedal', finish: 'metal', logo: 'stencil', trim: 'band' },
  wah: { body: '#26272a', ink: '#e4e4e4', accent: '#ff3b30', knob: 'chrome', finish: 'matte' },
  chorus: { body: '#57bfd1', ink: '#0d2a30', accent: '#ff3b30', knob: 'pedal', finish: 'sparkle', logo: 'script', trim: 'pinstripe' },
  delay: { body: '#6c47c4', ink: '#f4efff', accent: '#ff3b30', knob: 'chrome', finish: 'sparkle', logo: 'script', trim: 'band' },
  reverb: { body: '#1d3557', ink: '#e8f1ff', accent: '#8fd3ff', knob: 'chrome', finish: 'metal', logo: 'script', trim: 'pinstripe' },
  volume: { body: '#45484e', ink: '#f0f0f0', accent: '#9ccc65', knob: 'pedal', finish: 'metal' },
  'boost.clean': { body: '#e9e4d8', ink: '#22201b', accent: '#ff3b30', knob: 'pedal', finish: 'gloss', logo: 'script', trim: 'pinstripe' },
  'boost.treble': { body: '#8f1f24', ink: '#ffe9d6', accent: '#ffd24d', knob: 'cream', finish: 'gloss', logo: 'script', trim: 'band' },
  'drive.open': { body: '#4d7f5b', ink: '#f2f7ea', accent: '#ff3b30', knob: 'cream', finish: 'matte', logo: 'script', trim: 'pinstripe' },
  'drive.stack': { body: '#1a1a1c', ink: '#e8c877', accent: '#ff3b30', knob: 'amp', finish: 'matte', logo: 'block', trim: 'band' },
  'drive.gold': { body: '#c39a3c', ink: '#2a1e08', accent: '#ff3b30', knob: 'cream', finish: 'sparkle', logo: 'script', trim: 'band' },
  'dist.classic': { body: '#e2622b', ink: '#1f0f07', accent: '#ff3b30', knob: 'pedal', finish: 'gloss', logo: 'block', trim: 'band' },
  'dist.grit': { body: '#2f3338', ink: '#e6eaee', accent: '#ff3b30', knob: 'pedal', finish: 'matte', logo: 'stencil', trim: 'pinstripe' },
  'dist.scoop': { body: '#2a1238', ink: '#e9d7ff', accent: '#c77dff', knob: 'chrome', finish: 'metal', logo: 'stencil', trim: 'band' },
  'dist.tight': { body: '#101418', ink: '#9fe870', accent: '#9fe870', knob: 'chrome', finish: 'matte', logo: 'stencil', trim: 'pinstripe' },
  'dist.bass': { body: '#1f4d46', ink: '#e4faf4', accent: '#ffb347', knob: 'pedal', finish: 'metal', logo: 'block', trim: 'band' },
  'fuzz.round': { body: '#a83a5b', ink: '#fff0e6', accent: '#ffd24d', knob: 'amp', finish: 'sparkle', logo: 'script', trim: 'pinstripe' },
  'fuzz.wall': { body: '#c9ccd1', ink: '#a3261f', accent: '#ff3b30', knob: 'pedal', finish: 'metal', logo: 'block', trim: 'pinstripe' },
  'fuzz.torn': { body: '#6e6a2c', ink: '#f7f2c8', accent: '#ff3b30', knob: 'cream', finish: 'matte', logo: 'stencil', trim: 'band' },
  'fuzz.octave': { body: '#274b8f', ink: '#ffe28a', accent: '#ff3b30', knob: 'chrome', finish: 'sparkle', logo: 'script', trim: 'band' },
  acoustic: { body: '#a86f3a', ink: '#fff3df', accent: '#9ccc65', knob: 'cream', finish: 'matte', logo: 'script', trim: 'pinstripe' },
  envfilter: { body: '#d94f8a', ink: '#2a0a18', accent: '#ffe14d', knob: 'pedal', finish: 'sparkle', logo: 'script', trim: 'band' },
  flanger: { body: '#4a5a78', ink: '#eaf1ff', accent: '#ff3b30', knob: 'chrome', finish: 'metal', logo: 'script', trim: 'pinstripe' },
  'chorus.analog': { body: '#2f6fa8', ink: '#eaf6ff', accent: '#ff3b30', knob: 'cream', finish: 'matte', logo: 'script', trim: 'band' },
  vibrato: { body: '#3aa08a', ink: '#062a22', accent: '#ff3b30', knob: 'pedal', finish: 'gloss', logo: 'script', trim: 'band' },
  phaser: { body: '#e08a2a', ink: '#2a1606', accent: '#ff3b30', knob: 'pedal', finish: 'gloss', logo: 'script', trim: 'pinstripe' },
  vibe: { body: '#3a2f57', ink: '#efe6ff', accent: '#ffb347', knob: 'cream', finish: 'metal', logo: 'script', trim: 'band' },
  tremolo: { body: '#6aa84f', ink: '#10240a', accent: '#ff3b30', knob: 'pedal', finish: 'gloss', logo: 'script', trim: 'pinstripe' },
  octaver: { body: '#7a4a2a', ink: '#ffe9cf', accent: '#ff3b30', knob: 'cream', finish: 'metal', logo: 'block', trim: 'band' },
  harmony: { body: '#c94f4f', ink: '#fff2ea', accent: '#ffe28a', knob: 'chrome', finish: 'sparkle', logo: 'script', trim: 'pinstripe' },
  bend: { body: '#a31f2b', ink: '#f7e6e6', accent: '#ff3b30', knob: 'pedal', finish: 'gloss', logo: 'block', trim: 'band' },
  'echo.analog': { body: '#8a2f4a', ink: '#ffe9ef', accent: '#ff3b30', knob: 'cream', finish: 'matte', logo: 'script', trim: 'pinstripe' },
  'echo.reel': { body: '#4a5a3a', ink: '#f4f0d8', accent: '#ff5b4f', knob: 'cream', finish: 'matte', logo: 'script', trim: 'band' },
  'echo.oil': { body: '#2b3a3f', ink: '#d8e8d8', accent: '#ffb347', knob: 'gold', finish: 'metal', logo: 'script', trim: 'band' },
  'boost.tape': { body: '#b7a98a', ink: '#2b2416', accent: '#ff5b4f', knob: 'cream', finish: 'matte', logo: 'script', trim: 'band' },
  'drive.wide': { body: '#e6e1d6', ink: '#1f3a5f', accent: '#ff3b30', knob: 'chrome', finish: 'gloss', logo: 'block', trim: 'band' },
  'drive.valve': { body: '#5b2320', ink: '#ffe3c4', accent: '#ffb347', knob: 'gold', finish: 'metal', logo: 'script', trim: 'pinstripe' },
  'drive.brown': { body: '#6e4526', ink: '#ffe9cf', accent: '#ff8a3c', knob: 'amp', finish: 'sparkle', logo: 'stencil', trim: 'band' },
  'dist.raspy': { body: '#d6c02e', ink: '#231f06', accent: '#ff3b30', knob: 'pedal', finish: 'matte', logo: 'block', trim: 'pinstripe' },
  'dist.saw': { body: '#17181a', ink: '#ff7a1f', accent: '#ff7a1f', knob: 'pedal', finish: 'gloss', logo: 'stencil', trim: 'band' },
  'fuzz.bite': { body: '#7d8790', ink: '#1a1d20', accent: '#ff3b30', knob: 'cream', finish: 'metal', logo: 'block', trim: 'band' },
  'fuzz.wasp': { body: '#23211a', ink: '#ffd83a', accent: '#ffd83a', knob: 'pedal', finish: 'gloss', logo: 'script', trim: 'pinstripe' },
  'fuzz.canyon': { body: '#b4552f', ink: '#fff0dc', accent: '#6fd0c8', knob: 'chrome', finish: 'sparkle', logo: 'stencil', trim: 'pinstripe' },
  'phaser.two': { body: '#f0a94a', ink: '#2a1606', accent: '#ff3b30', knob: 'cream', finish: 'matte', logo: 'script', trim: 'band' },
  'phaser.pebble': { body: '#8f989f', ink: '#1f2a33', accent: '#ff3b30', knob: 'chrome', finish: 'metal', logo: 'block', trim: 'band' },
  'phaser.ten': { body: '#a83f1c', ink: '#ffeeda', accent: '#ffd24d', knob: 'pedal', finish: 'sparkle', logo: 'block', trim: 'pinstripe' },
  'flanger.liquid': { body: '#3f8f8a', ink: '#effffc', accent: '#ff3b30', knob: 'chrome', finish: 'metal', logo: 'script', trim: 'band' },
  'chorus.deep': { body: '#23408f', ink: '#e6f0ff', accent: '#8fd3ff', knob: 'cream', finish: 'sparkle', logo: 'block', trim: 'band' },
  'echo.drift': { body: '#7a6aa0', ink: '#f7f1ff', accent: '#ffb347', knob: 'cream', finish: 'metal', logo: 'script', trim: 'pinstripe' },
  spring: { body: '#2a5a6a', ink: '#e6f7fb', accent: '#ffcf4a', knob: 'cream', finish: 'matte', logo: 'script', trim: 'band' },
  swell: { body: '#7f8fa8', ink: '#101722', accent: '#ff3b30', knob: 'chrome', finish: 'metal', logo: 'script', trim: 'pinstripe' },
};

const rackLooks: Record<string, Partial<Look>> = {
  'rack.fet': { face: 'black', body: '#151617', ink: '#e9e6df', accent: '#ff5a3c', knob: 'chrome' },
  'rack.opto': { face: 'steel', body: '#c3c7cc', ink: '#1b1d21', accent: '#ff3b30', knob: 'amp' },
  'rack.varimu': { face: 'anodised', body: '#33414e', ink: '#eef1f4', accent: '#f2c14e', knob: 'cream' },
  'rack.limiter': { face: 'black', body: '#18191b', ink: '#f2f2f2', accent: '#ff3b30', knob: 'rack' },
  'rack.parametric': {
    face: 'steel',
    body: '#b9bec5',
    ink: '#17191c',
    accent: '#2f8cff',
    knob: 'rack',
  },
  'rack.graphic10': { face: 'black', body: '#141516', ink: '#e7e7e7', accent: '#43d17a', knob: 'rack', sliders: true },
  'rack.programeq': {
    face: 'anodised',
    body: '#3c5970',
    ink: '#f1ead8',
    accent: '#ffb347',
    knob: 'amp',
  },
  'rack.filter': { face: 'anodised', body: '#4b2d57', ink: '#f3e9f7', accent: '#d17bff', knob: 'chrome' },
  'rack.phaser': { face: 'anodised', body: '#a9502a', ink: '#fff1e6', accent: '#ffd25e', knob: 'cream' },
  'rack.flanger': { face: 'steel', body: '#a7adb5', ink: '#15171a', accent: '#ff3b30', knob: 'chrome' },
  'rack.ensemble': { face: 'anodised', body: '#2a6a6e', ink: '#e8fbfb', accent: '#8ff0e8', knob: 'cream' },
  'rack.rotary': { face: 'cream', body: '#e4d9bd', ink: '#2a2418', accent: '#c0392b', knob: 'gold' },
  'rack.autopan': { face: 'black', body: '#17181a', ink: '#e6e6e6', accent: '#7ee081', knob: 'chrome' },
  'rack.crusher': { face: 'black', body: '#15161a', ink: '#e9e9ee', accent: '#ff4fa3', knob: 'chrome' },
  'rack.transient': { face: 'anodised', body: '#6a3a24', ink: '#fff1e4', accent: '#ff9a3c', knob: 'chrome' },
  'rack.gater': { face: 'anodised', body: '#27405e', ink: '#eaf3ff', accent: '#5fd0ff', knob: 'chrome' },
  'rack.noise': { face: 'hammertone', body: '#5a4a3a', ink: '#f4ecdc', accent: '#ffb84d', knob: 'cream' },
  'rack.resonator': { face: 'anodised', body: '#3b2f63', ink: '#f0ebff', accent: '#b79bff', knob: 'cream' },
  'rack.graindelay': { face: 'anodised', body: '#1f4a46', ink: '#e6fbf6', accent: '#4fe0c4', knob: 'chrome' },
  'rack.scrub': { face: 'black', body: '#1a1520', ink: '#f1e9ff', accent: '#c77dff', knob: 'chrome' },
  'rack.slicer': { face: 'anodised', body: '#6b2230', ink: '#ffeef0', accent: '#ff5d73', knob: 'chrome' },
  'rack.stutter': { face: 'hammertone', body: '#3d4433', ink: '#f2f5e6', accent: '#c8f04a', knob: 'cream' },
  'rack.ringmod': { face: 'hammertone', body: '#5d6237', ink: '#f6f3df', accent: '#ffcf4a', knob: 'cream' },
  'rack.stereodelay': { face: 'glass', body: '#0e1114', ink: '#cfe8ff', accent: '#4fc3f7', knob: 'rack' },
  'rack.tapeecho': { face: 'hammertone', body: '#3d5946', ink: '#f2efe2', accent: '#ff5b4f', knob: 'cream' },
  'rack.plate': { face: 'steel', body: '#d4d8dd', ink: '#1a1c20', accent: '#3aa0ff', knob: 'rack' },
  'rack.hall': { face: 'glass', body: '#0c1013', ink: '#d6f6ff', accent: '#5ee7ff', knob: 'rack' },
  'rack.room': { face: 'glass', body: '#100f0c', ink: '#ffe8c2', accent: '#ffb547', knob: 'rack' },
  'rack.shimmer': { face: 'steel', body: '#dfe5ee', ink: '#1a1f29', accent: '#9a7bff', knob: 'chrome' },
  'rack.reverse': { face: 'black', body: '#141317', ink: '#ece6ff', accent: '#a98bff', knob: 'chrome' },
  'rack.pitch': { face: 'glass', body: '#0c110d', ink: '#d9ffd9', accent: '#5dff8a', knob: 'rack' },
  'rack.tape': { face: 'hammertone', body: '#4a4d52', ink: '#f0ede4', accent: '#ffb000', knob: 'amp' },
  'rack.enhancer': { face: 'anodised', body: '#1f3b5c', ink: '#e7f1ff', accent: '#6fb6ff', knob: 'chrome' },
  'rack.console': { face: 'steel', body: '#8f9aa6', ink: '#14181d', accent: '#ff6a3c', knob: 'cream' },
  'rack.stepfilter': { face: 'black', body: '#14171a', ink: '#e4f2ea', accent: '#6be08f', knob: 'chrome' },
  'rack.formant': { face: 'anodised', body: '#7a2f55', ink: '#ffeaf4', accent: '#ff8ac2', knob: 'cream' },
  'rack.modulator': { face: 'anodised', body: '#2f3a78', ink: '#e8ecff', accent: '#7f9bff', knob: 'chrome' },
  'rack.saturator': { face: 'hammertone', body: '#6b2a1e', ink: '#ffeede', accent: '#ff7a3c', knob: 'amp' },
  'rack.cassette': { face: 'cream', body: '#d9d2bf', ink: '#26231c', accent: '#d9532c', knob: 'rack' },
};

const byType: Record<string, Partial<Look>> = { ...ampLooks, ...cabLooks, ...stompLooks, ...rackLooks };

const byCategory: Record<Category, Look> = {
  stomp: { shape: 'pedal', body: '#3a7bd5', ink: '#ffffff', accent: '#ff3b30', knob: 'pedal', finish: 'gloss', logo: 'block', trim: 'pinstripe' },
  amp: {
    shape: 'amp',
    body: '#1b1b1b',
    ink: '#efe6cf',
    accent: '#d4a017',
    knob: 'amp',
    finish: 'tolex',
    panel: 'black',
    piping: '#cfcfcf',
    grille: '#3a3a3a',
    logo: 'block',
  },
  cab: { shape: 'cab', body: '#211e1b', ink: '#d9cfbc', accent: '#c9a227', knob: 'amp', finish: 'tolex', grille: '#3b352c', piping: '#cfcfcf', logo: 'block' },
  rack: { shape: 'rack', body: '#2b2d31', ink: '#e6e6e6', accent: '#4fc3f7', knob: 'rack', finish: 'metal', face: 'black' },
  capture: { shape: 'pedal', body: '#123c3a', ink: '#e8f7f5', accent: '#2ec4b6', knob: 'chrome', finish: 'matte' },
  utility: { shape: 'rack', body: '#33363b', ink: '#e6e6e6', accent: '#9ccc65', knob: 'rack', finish: 'metal' },
};

// The combos, and how tall each one's cloth is: 880 times the real cabinet's height over its width, less the
// 156 of the panel and frame. The sizes are in SOURCES.md.
const cloth: Record<string, number> = {
  'amp.silverbell': 518,
  'amp.glasswing': 564,
  'amp.hearthlight': 663,
  'amp.chimewood': 564,
  'amp.bramble': 744,
  'amp.littleember': 659,
  'amp.porchlight': 458,
  'amp.lamplight': 540,
  'amp.haystack': 548,
  'amp.larkspur': 614,
};

export function lookFor(type: string, category: Category): Look {
  return { ...byCategory[category], ...byType[type], combo: cloth[type] };
}

// Cone layout for a cabinet, from its status (built-in cabs report it).
export function conesFor(status: Record<string, unknown> | undefined): number {
  const n = Number(status?.cones ?? 4);
  return [1, 2, 3, 4, 8].includes(n) ? n : 4;
}
