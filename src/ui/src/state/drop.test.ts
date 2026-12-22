import { describe, expect, it } from 'vitest';
import type { ZoneInfo } from '../bridge/types';
import { dropAt, landing } from './drop';

const pedals = [
  { left: 0, right: 40 },
  { left: 50, right: 90 },
];
const zone = (nodes: number[], capacity: number) => ({ id: 'pre', role: 'stomps', stage: 'pre', nodes, capacity }) as unknown as ZoneInfo;
const gear = { kind: 'gear', type: 'x', category: 'stomp' } as const;

describe('where a drop lands', () => {
  it('replaces the unit it is dropped on the middle of', () => {
    expect(dropAt(pedals, 72, { insert: true, replace: true })).toEqual({ on: 'unit', index: 1 });
  });
  it('goes between two units, or at either end', () => {
    const can = { insert: true, replace: true };
    expect(dropAt(pedals, 45, can)).toEqual({ on: 'gap', index: 1 });
    expect(dropAt(pedals, 2, can)).toEqual({ on: 'gap', index: 0 });
    expect(dropAt(pedals, 200, can)).toEqual({ on: 'gap', index: 2 });
    expect(dropAt([], 5, can)).toEqual({ on: 'gap', index: 0 });
  });
  it('takes the nearest unit when there is no room for more', () => {
    expect(dropAt(pedals, 200, { insert: false, replace: true })).toEqual({ on: 'unit', index: 1 });
  });
  it('never replaces with a unit that is only being moved', () => {
    expect(dropAt(pedals, 20, { insert: true, replace: false })).toEqual({ on: 'gap', index: 1 });
    expect(dropAt(pedals, 20, { insert: false, replace: false })).toBeNull();
  });
});

describe('what a section allows', () => {
  it('swaps only, once full', () => {
    expect(landing(zone([1, 2], 2), gear)).toEqual({ insert: false, replace: true });
    expect(landing(zone([], 2), gear)).toEqual({ insert: true, replace: false });
  });
  it('lets a unit move within its own full section but not into another', () => {
    expect(landing(zone([1, 2], 2), { kind: 'node', id: 1, category: 'stomp', fromZone: 'pre' }).insert).toBe(true);
    expect(landing(zone([1, 2], 2), { kind: 'node', id: 9, category: 'stomp', fromZone: 'b0.loop' }).insert).toBe(false);
  });
  it('refuses gear that does not fit', () => {
    expect(landing(zone([1], 2), { kind: 'gear', type: 'c', category: 'cab' })).toEqual({ insert: false, replace: false });
  });
});
