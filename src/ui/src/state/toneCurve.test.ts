import { describe, expect, it } from 'vitest';
import { curvePath } from './toneCurve';

describe('curvePath', () => {
  it('runs from edge to edge, with 0 dB in the middle and louder above it', () => {
    expect(curvePath([0, 10, -10], 100, 40, 20)).toBe('M0.0 20.0L50.0 10.0L100.0 30.0');
  });
  it('stays inside the picture', () => {
    expect(curvePath([99, -99], 100, 40, 20)).toBe('M0.0 0.0L100.0 40.0');
  });
});
