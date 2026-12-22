import { describe, expect, it } from 'vitest';
import catalog from '../bridge/generated/catalog.json';
import { coneGains, geometryOf } from './cabGeometry';

const traits = (type: string) => (catalog as { type: string; traits?: Record<string, unknown> }[]).find((g) => g.type === type)?.traits;

describe('cab room geometry', () => {
  it('reads the cone layout the engine publishes', () => {
    const g = geometryOf(traits('cab.vintage412'));
    expect(g?.centres).toHaveLength(4);
    expect(geometryOf(traits('cab.open112'))?.centres).toHaveLength(1);
    expect(geometryOf({})).toBeNull();
  });

  it('bleeds more from the other cones as the mic moves back', () => {
    const g = geometryOf(traits('cab.vintage412'))!;
    const close = coneGains(g, 0, 0, 0, 0);
    const far = coneGains(g, 0, 0, 0, 1);
    expect(close[0]).toBe(1);
    for (let j = 1; j < 4; j++) {
      expect(close[j]).toBeLessThan(0.1);
      expect(far[j]).toBeGreaterThan(close[j]! * 4);
    }
    expect(close[3]).toBeLessThan(close[1]!); // the diagonal cone is furthest
  });
});
