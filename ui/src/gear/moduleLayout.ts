// How a rack unit's controls are arranged on its upright panel. Every unit
// is one bay wide, whatever it has on it: a crowded one gets smaller knobs
// and more columns, not a wider panel.
import type { ParamInfo } from '../bridge/types';

// The room inside the panel's milled field (.module__body).
export const FIELD_HEIGHT = 366;

// Many-position choices are rotary switches, so they sit with the knobs.
export const isDial = (p: ParamInfo) => p.kind === 'continuous' || (p.kind === 'choice' && (p.choices?.length ?? 0) > 4);

export interface ModuleLayout {
  dials: ParamInfo[];
  toggles: ParamInfo[];
  selectors: ParamInfo[];
  columns: 1 | 2 | 3;
  size: number; // knob diameter
  lead: number; // diameter of a first knob that has a row to itself, or 0
}

const LABEL = 18;
const READOUT = 21;
const ROW_GAP = 10;
const TOGGLE_ROW = 66;
// A selector: its name, then its buttons, on two lines when they are long.
const selectorHeight = (p: ParamInfo) => ((p.choices ?? []).join('').length + (p.choices?.length ?? 0) * 2 > 24 ? 66 : 44);

export function moduleLayout(params: ParamInfo[], readout: boolean): ModuleLayout {
  const dials = params.filter(isDial);
  const toggles = params.filter((p) => p.kind === 'toggle');
  const selectors = params.filter((p) => p.kind === 'choice' && !isDial(p));
  const switches = Math.ceil(toggles.length / 2) * TOGGLE_ROW + selectors.reduce((h, p) => h + selectorHeight(p) + ROW_GAP, 0);
  const room = FIELD_HEIGHT - switches;
  const cell = (size: number) => size + LABEL + (readout ? READOUT : 0);
  const height = (rows: number, size: number, lead: number) => rows * cell(size) + (rows - 1) * ROW_GAP + (lead ? cell(lead) + (rows ? ROW_GAP : 0) : 0);
  const made = (columns: 1 | 2 | 3, size: number, lead = 0): ModuleLayout => ({ dials, toggles, selectors, columns, size, lead });

  const n = dials.length;
  if (n <= 2 && height(n, 62, 0) <= room) return made(1, 62);
  for (const size of [56, 52, 48, 44]) {
    // An odd knob out leads, larger, above the pairs.
    if (n % 2 === 1 && height((n - 1) / 2, size, size + 8) <= room) return made(2, size, size + 8);
    if (n % 2 === 0 && height(n / 2, size, 0) <= room) return made(2, size);
  }
  for (const size of [40, 36]) if (height(Math.ceil(n / 3), size, 0) <= room) return made(3, size);
  return made(3, 32);
}
