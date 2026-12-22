// What the timeline shows: sizes, and time to pixels and back.
import type { RecProject } from '../bridge/types';
import { beatSamples } from '../state/recorder';

export const TRACK_COLORS = ['#d9a441', '#47b3a6', '#d4644f', '#5d8fdb', '#83b85c', '#a97fd6', '#e08c3e', '#d1709f'];

export const LANE_H = 46;

export const HEAD_W = 188;

export const MIN_CLIP = 64;

export interface View {
  sr: number;
  pps: number; // pixels per second
  grid: number; // snap grid, samples
  toX: (samples: number) => number;
  toS: (x: number) => number;
  snap: (samples: number, free?: boolean) => number;
}

export function makeView(project: RecProject, pps: number): View {
  const sr = project.sampleRate;
  const beat = beatSamples(project);
  const beatPx = (beat / sr) * pps;
  const bar = beat * project.beatsPerBar;
  const barPx = beatPx * project.beatsPerBar;
  // Beats when they're far enough apart to aim at, otherwise bars (or more).
  const grid = beatPx >= 14 ? beat : bar * Math.max(1, Math.ceil(14 / barPx));
  return {
    sr,
    pps,
    grid,
    toX: (s) => (s / sr) * pps,
    toS: (x) => Math.max(0, Math.round((x / pps) * sr)),
    snap: (s, free) => (project.settings.snap && !free ? Math.max(0, Math.round(s / grid) * grid) : Math.max(0, Math.round(s))),
  };
}
