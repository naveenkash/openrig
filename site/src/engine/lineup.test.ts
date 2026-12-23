import { expect, test } from 'vitest';
import { spread } from './lineupParts';

test('however many pieces there are, the line-up fits its room, in order, with the one at the hand twice the size', () => {
  for (const [count, hand, wide] of [
    [6, 0, 28],
    [54, 20, 28],
    [34, 0, 90],
    [500, 499, 28],
  ]) {
    const at = spread(Array(count).fill(wide), hand, 1200),
      xs = at.map((p) => p.x);
    expect(xs[0] - (wide * at[0].size) / 2).toBeGreaterThanOrEqual(0);
    expect(xs.at(-1)! + (wide * at.at(-1)!.size) / 2).toBeLessThanOrEqual(1200);
    expect([...xs].sort((a, b) => a - b)).toEqual(xs);
    expect(at[hand].size).toBe(2);
  }
});
