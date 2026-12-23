import { describe, expect, it } from 'vitest';
import catalog from '../bridge/generated/catalog.json';
import type { GearInfo, NodeInfo } from '../bridge/types';
import { picturesOf, sharedParts } from './pictures';

const files = import.meta.glob('../../public/art/*.webp');
const gear = catalog as unknown as GearInfo[];
const atDefaults = (g: GearInfo) =>
  ({ type: g.type, params: (g.params ?? []).map((p) => ({ ...p, value: p.default })), status: g.traits ?? {} }) as unknown as NodeInfo;

describe('the pictures loaded before gear is shown', () => {
  it('are all there, for every model', () => {
    const missing = [...sharedParts, ...gear.flatMap((g) => picturesOf(atDefaults(g)))].filter((name) => !(`../../public/art/${name}.webp` in files));
    expect(missing).toEqual([]);
  });

  it('take in the speakers and mics fitted in a cab', () => {
    const cab = atDefaults(gear.find((g) => g.type === 'cab.vintage412')!);
    const names = picturesOf({ ...cab, params: cab.params.map((p) => (p.id === 'speaker2' ? { ...p, value: 7 } : p)) });
    expect(names).toContain('speaker7');
    expect(names.some((name) => name.startsWith('mic.'))).toBe(true);
  });
});
