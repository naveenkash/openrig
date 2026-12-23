import { describe, expect, it } from 'vitest';
import catalog from '../bridge/generated/catalog.json';
import { KNOB_POSITIONS, knobPosition } from './art';

const files = import.meta.glob('../../public/art/*.webp');
const has = (name: string) => `../../public/art/${name}.webp` in files;

describe('the pictures of the gear', () => {
  it('there is one of every piece of gear, large and small', () => {
    const missing = catalog.map((gear) => gear.type).filter((type) => !has(type) || !has(`${type}.small`));
    expect(missing, 'run tools/gearart/make.mjs').toEqual([]);
  });

  it('there is one of every speaker', () => {
    const params: { id: string; choices?: string[] }[] = catalog.flatMap((gear) => gear.params);
    const speakers = params.find((param) => param.id === 'speaker1')?.choices ?? [];
    expect(speakers.length).toBeGreaterThan(0);
    expect(speakers.map((_, i) => `speaker${i}`).filter((name) => !has(name))).toEqual([]);
  });
});

describe('knobPosition', () => {
  it('runs from the first picture to the last, and stays inside', () => {
    expect(knobPosition(0)).toBe('0% 0%');
    expect(knobPosition(-1)).toBe('0% 0%');
    expect(knobPosition(1)).toBe(knobPosition(2));
    // The last of 101 stands first in the tenth row of eleven.
    expect(knobPosition(1)).toBe('10% 100%');
  });

  it('gives every position its own picture', () => {
    const all = Array.from({ length: KNOB_POSITIONS }, (_, i) => knobPosition(i / (KNOB_POSITIONS - 1)));
    expect(new Set(all).size).toBe(KNOB_POSITIONS);
  });
});
