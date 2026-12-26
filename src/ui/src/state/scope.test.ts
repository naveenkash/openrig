import { describe, expect, it } from 'vitest';
import { loudest, nextRange, placeOfHz, settle } from './scope';

describe('the wave’s height', () => {
  it('grows at once when the wave would be cut off', () => {
    expect(nextRange({ range: 0.1, smallFor: 12 }, 0.4)).toEqual({ range: 0.5, smallFor: 0 });
  });
  it('shrinks only once the wave has stayed small', () => {
    let now = { range: 1, smallFor: 0 };
    for (let i = 0; i < 29; i++) now = nextRange(now, 0.08);
    expect(now.range).toBe(1);
    expect(nextRange(now, 0.9)).toEqual({ range: 1, smallFor: 0 });
    expect(nextRange(now, 0.08).range).toBe(0.1);
  });
  it('has an end, for a sound far over full scale and for silence', () => {
    expect(nextRange({ range: 1, smallFor: 0 }, 5000).range).toBe(10);
    expect(nextRange({ range: 0.1, smallFor: 29 }, 0).range).toBe(0.05);
  });
  it('reads the loudest of either sign, and of nothing', () => {
    expect(loudest([0.2, -0.7, 0.3])).toBe(0.7);
    expect(loudest([])).toBe(0);
  });
});

describe('the spectrum', () => {
  it('rises at once and falls slowly', () => {
    expect(settle([-20, -60], [-50, -30])).toEqual([-21.5, -30]);
  });
  it('starts again when the number of points changes', () => {
    expect(settle([], [-50, -30])).toEqual([-50, -30]);
    expect(settle([-10, -10], [])).toEqual([]);
  });
  it('spaces octaves evenly', () => {
    const ends: [number, number] = [20, 20000];
    expect(placeOfHz(20, ends)).toBe(0);
    expect(placeOfHz(20000, ends)).toBeCloseTo(1);
    expect(placeOfHz(200, ends) - placeOfHz(100, ends)).toBeCloseTo(placeOfHz(8000, ends) - placeOfHz(4000, ends));
  });
});
