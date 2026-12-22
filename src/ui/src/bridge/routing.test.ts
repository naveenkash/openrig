import { describe, expect, it } from 'vitest';
import examples from './generated/chainTypeExamples.json';
import { convertChainType, type RigDoc } from './routing';

type ChainType = Parameters<typeof convertChainType>[1];
const cases = examples as unknown as { from: RigDoc; to: ChainType; result: RigDoc }[];

describe('convertChainType', () => {
  it.each(cases.map((c) => [c.from.chainType, c.to, c] as const))('%s to %s gives what the engine gives', (_from, _to, c) => {
    expect(convertChainType(c.from, c.to)).toEqual(c.result);
  });

  const rig: RigDoc = {
    chainType: 'single',
    zones: {
      pre: Array.from({ length: 8 }, (_, i) => ({ type: 'overdrive', id: i + 1 })),
      'b0.amp': [{ type: 'amp.amberline', id: 20 }],
      'b0.cab': [{ type: 'cab.vintage412', id: 21 }],
      'b0.post': [1, 2, 3].map((i) => ({ type: 'delay', id: 30 + i })),
    },
  };

  it('keeps the main path and copies it into new branches without ids', () => {
    const out = convertChainType(rig, 'split3');
    expect(out.zones.pre).toHaveLength(6);
    expect(out.zones['b0.pre']?.map((b) => b.id)).toEqual([7, 8]);
    expect(out.zones['b0.amp']?.[0]?.id).toBe(20);
    expect(out.zones['b2.amp']?.[0]).toEqual({ type: 'amp.amberline' });
    expect(out.zones['b2.pre']).toHaveLength(2);
    // The rack holds 2 in splits; the third goes to master.
    expect(out.zones['b0.post']).toHaveLength(2);
    expect(out.zones.master?.map((b) => b.id)).toEqual([33]);
  });

  it('pans the sides hard in parallel and recentres on the way out', () => {
    const par = convertChainType(rig, 'parallel');
    expect(par.mixer?.params?.['a.pan']).toBe(-100);
    expect(par.mixer?.params?.['b.pan']).toBe(100);
    expect(par.zones.inR?.every((b) => b.id === undefined)).toBe(true);
    const back = convertChainType(par, 'single');
    expect(back.mixer?.params?.['a.pan']).toBe(0);
    expect(back.zones['b1.amp']).toBeUndefined();
  });
});
