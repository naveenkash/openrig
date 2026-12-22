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
  trim?: 'pinstripe' | 'band'; // pedal paintwork: a line round the face, or the name on a painted band
  face?: RackFace;
  // Rack units: parameter ids by column, stacked; the rest follow in a row.
  columns?: string[][];
  sliders?: boolean; // a graphic EQ: vertical sliders instead of knobs
}

const byType: Record<string, Partial<Look>> = {
  // Amps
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
  'amp.amberline': { body: '#5b3b22', panel: 'gold', piping: '#efe3c6', grille: '#b49d74', knob: 'amp', accent: '#f2c14e', ink: '#2a1c0c', logo: 'script' },
  'amp.redline': { body: '#19191a', panel: 'red', piping: '#d6d6d6', grille: '#2c2c2e', knob: 'chrome', accent: '#ff4b3e', ink: '#fff4f0', logo: 'block' },
  'amp.ironclad': { body: '#2a2c30', panel: 'black', piping: '#8a8f96', grille: '#19191b', knob: 'chrome', accent: '#ff2b2b', ink: '#e8e8e8', logo: 'stencil' },
  'amp.deepwell': { body: '#1e2a37', panel: 'silver', piping: '#dfe4ea', grille: '#5b6570', knob: 'pedal', accent: '#4fc3f7', ink: '#141820', logo: 'block' },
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
  // Cabinets
  'cab.open112': { body: '#1b1b1d', grille: '#70757c', piping: '#c9ccd1', accent: '#8fd0ff', logo: 'script' },
  'cab.studio212': { body: '#222224', grille: '#2c2c2e', piping: '#bfbfbf', accent: '#d0d0d0', logo: 'block' },
  'cab.vintage412': { body: '#5b3b22', grille: '#b49d74', piping: '#efe3c6', accent: '#f2c14e', logo: 'script' },
  'cab.modern412': { body: '#2a2c30', grille: '#19191b', piping: '#8a8f96', accent: '#ff2b2b', logo: 'stencil' },
  'cab.bass410': { body: '#1e2a37', grille: '#5b6570', piping: '#dfe4ea', accent: '#4fc3f7', logo: 'block' },
  'cab.bass115': { body: '#1e2a37', grille: '#47505a', piping: '#dfe4ea', accent: '#4fc3f7', logo: 'block' },
  ircab: { shape: 'cab', body: '#24211e', grille: '#3b352c', piping: '#c9a227', accent: '#c9a227', logo: 'block' },
  // Core stomps (M3)
  gate: { body: '#3b3f46', ink: '#e9edf2', accent: '#43d17a', knob: 'pedal', finish: 'metal', logo: 'stencil', trim: 'pinstripe' },
  compressor: { body: '#1f63a8', ink: '#f2f6fb', accent: '#ff5b4f', knob: 'chrome', finish: 'gloss', logo: 'block', trim: 'band' },
  overdrive: { body: '#d9a92f', ink: '#1f1a0e', accent: '#ff3b30', knob: 'pedal', finish: 'gloss', logo: 'block', trim: 'pinstripe' },
  eq5: { body: '#d7dbe0', ink: '#1d2024', accent: '#ff3b30', knob: 'pedal', finish: 'metal', logo: 'stencil', trim: 'band' },
  wah: { body: '#26272a', ink: '#e4e4e4', accent: '#ff3b30', knob: 'chrome', finish: 'matte' },
  chorus: { body: '#57bfd1', ink: '#0d2a30', accent: '#ff3b30', knob: 'pedal', finish: 'sparkle', logo: 'script', trim: 'pinstripe' },
  delay: { body: '#6c47c4', ink: '#f4efff', accent: '#ff3b30', knob: 'chrome', finish: 'sparkle', logo: 'script', trim: 'band' },
  reverb: { body: '#1d3557', ink: '#e8f1ff', accent: '#8fd3ff', knob: 'chrome', finish: 'metal', logo: 'script', trim: 'pinstripe' },
  volume: { body: '#45484e', ink: '#f0f0f0', accent: '#9ccc65', knob: 'pedal', finish: 'metal' },
  // Studio racks (M9)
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
    columns: [
      ['lowCut'],
      ['lowFreq', 'lowGain'],
      ['mid1Freq', 'mid1Gain', 'mid1Q'],
      ['mid2Freq', 'mid2Gain', 'mid2Q'],
      ['highFreq', 'highGain'],
      ['highCut'],
      ['output'],
    ],
  },
  'rack.graphic10': { face: 'black', body: '#141516', ink: '#e7e7e7', accent: '#43d17a', knob: 'rack', sliders: true },
  'rack.programeq': {
    face: 'anodised',
    body: '#3c5970',
    ink: '#f1ead8',
    accent: '#ffb347',
    knob: 'amp',
    columns: [
      ['lowFreq', 'lowBoost', 'lowAtten'],
      ['highFreq', 'highBoost', 'bandwidth'],
      ['attenFreq', 'highAtten'],
      ['drive', 'output'],
    ],
  },
  'rack.filter': { face: 'anodised', body: '#4b2d57', ink: '#f3e9f7', accent: '#d17bff', knob: 'chrome' },
  'rack.phaser': { face: 'anodised', body: '#a9502a', ink: '#fff1e6', accent: '#ffd25e', knob: 'cream' },
  'rack.flanger': { face: 'steel', body: '#a7adb5', ink: '#15171a', accent: '#ff3b30', knob: 'chrome' },
  'rack.ensemble': { face: 'anodised', body: '#2a6a6e', ink: '#e8fbfb', accent: '#8ff0e8', knob: 'cream' },
  'rack.rotary': { face: 'cream', body: '#e4d9bd', ink: '#2a2418', accent: '#c0392b', knob: 'amp' },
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
};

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

export function lookFor(type: string, category: Category): Look {
  return { ...byCategory[category], ...byType[type] };
}

// Cone layout for a cabinet, from its status (built-in cabs report it).
export function conesFor(status: Record<string, unknown> | undefined): number {
  const n = Number(status?.cones ?? 4);
  return n === 1 || n === 2 || n === 4 ? n : 4;
}
