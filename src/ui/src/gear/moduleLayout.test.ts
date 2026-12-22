import { describe, expect, it } from 'vitest';
import catalog from '../bridge/generated/catalog.json';
import type { ParamInfo } from '../bridge/types';
import { lookFor } from './looks';
import { FIELD_HEIGHT, moduleLayout } from './moduleLayout';

const racks = (catalog as unknown as { type: string; name: string; category: 'rack'; params: ParamInfo[] }[]).filter((g) => g.category === 'rack');

describe('a rack unit on one bay', () => {
  it('has rack units to lay out', () => expect(racks.length).toBeGreaterThan(20));

  it.each(racks.map((g) => [g.name, g] as const))('%s: every control is on the panel once', (_, g) => {
    const l = moduleLayout(g.params, lookFor(g.type, g.category).face === 'glass');
    const ids = [...l.dials, ...l.toggles, ...l.selectors].map((p) => p.id).sort();
    expect(ids).toEqual(g.params.map((p) => p.id).sort());
  });

  it.each(racks.filter((g) => !lookFor(g.type, g.category).sliders).map((g) => [g.name, g] as const))('%s: its knobs fit and can be gripped', (_, g) => {
    const l = moduleLayout(g.params, lookFor(g.type, g.category).face === 'glass');
    const rows = l.lead ? (l.dials.length - 1) / 2 : Math.ceil(l.dials.length / l.columns);
    expect(l.size).toBeGreaterThanOrEqual(36);
    // The knobs alone, leaving out their names and the switches: the browser check covers those.
    expect(rows * l.size + l.lead).toBeLessThan(FIELD_HEIGHT);
    expect(l.columns * l.size).toBeLessThan(172);
  });

  it('gives a sparse unit bigger knobs than a crowded one', () => {
    const knob = (id: string) => ({ id, name: id, kind: 'continuous' }) as ParamInfo;
    const of = (n: number) =>
      moduleLayout(
        Array.from({ length: n }, (_, i) => knob(`k${i}`)),
        false,
      );
    expect([of(2).columns, of(6).columns, of(13).columns]).toEqual([1, 2, 3]);
    expect(of(2).size).toBeGreaterThan(of(6).size);
    expect(of(6).size).toBeGreaterThan(of(13).size);
    expect(of(5).lead).toBeGreaterThan(of(5).size);
  });
});
