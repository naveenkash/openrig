import { describe, expect, it } from 'vitest';
import { formatValue, fromNormalised, toNormalised } from './paramMath';

const hz = { min: 20, max: 300, skew: 80, kind: 'continuous' as const };
const db = { min: -24, max: 12, skew: 0, kind: 'continuous' as const };

describe('paramMath', () => {
  it('puts the skew centre at the middle of the knob', () => {
    expect(toNormalised(hz, 80)).toBeCloseTo(0.5, 6);
    expect(fromNormalised(hz, 0.5)).toBeCloseTo(80, 4);
  });

  it('round-trips values', () => {
    for (const v of [20, 33.3, 80, 150, 300]) expect(fromNormalised(hz, toNormalised(hz, v))).toBeCloseTo(v, 3);
    for (const v of [-24, -3, 0, 12]) expect(fromNormalised(db, toNormalised(db, v))).toBeCloseTo(v, 5);
  });

  it('clamps out-of-range input', () => {
    expect(toNormalised(db, 100)).toBe(1);
    expect(fromNormalised(db, -1)).toBe(-24);
  });

  it('snaps toggles and choices', () => {
    expect(fromNormalised({ min: 0, max: 1, skew: 0, kind: 'toggle' }, 0.6)).toBe(1);
    expect(fromNormalised({ min: 0, max: 3, skew: 0, kind: 'choice' }, 0.5)).toBe(2);
  });

  it('formats values with units', () => {
    expect(formatValue({ unit: 'Hz', kind: 'continuous' }, 2500)).toBe('2.50 kHz');
    expect(formatValue({ unit: 'Hz', kind: 'continuous' }, 80)).toBe('80.0 Hz');
    expect(formatValue({ unit: 'dB', kind: 'continuous' }, 3)).toBe('+3.0 dB');
    expect(formatValue({ unit: 'dB', kind: 'continuous' }, -6)).toBe('-6.0 dB');
    expect(formatValue({ unit: '', kind: 'toggle' }, 1)).toBe('On');
    expect(formatValue({ unit: '', kind: 'choice', choices: ['A', 'B'] }, 1)).toBe('B');
  });
});
