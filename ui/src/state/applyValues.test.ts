import { describe, expect, it } from 'vitest';
import type { NodeInfo, RigSnapshot } from '../bridge/types';
import { applyValues } from './applyValues';

const rigWith = (status: Record<string, unknown>): RigSnapshot =>
  ({
    nodes: { '7': { id: 7, type: 'nam', name: 'Capture Amp', category: 'amp', group: '', bypass: false, params: [], status } as unknown as NodeInfo },
    globals: [],
    session: {},
    latency: 0,
    tempo: 120,
  }) as unknown as RigSnapshot;

describe('applyValues', () => {
  // Updates are merged into what the window already has, so a capture that is cleared has to arrive as
  // "model: null": if the update only left `model` out, the old capture's name would stay on the amp.
  it('takes a cleared capture off the amp', () => {
    const loaded = rigWith({ status: 'ready', error: '', file: '/a.nam', model: { name: 'Plexi' } });
    const cleared = applyValues(loaded, { nodes: { '7': { status: { status: 'empty', file: '', model: null } } } });
    expect(cleared.nodes['7']!.status.model).toBeNull();
    expect(cleared.nodes['7']!.status.status).toBe('empty');
  });

  it('keeps what an update does not mention', () => {
    const loaded = rigWith({ status: 'ready', error: '', file: '/a.nam', model: { name: 'Plexi' } });
    const next = applyValues(loaded, { nodes: { '7': { status: { latency: 12 } } } });
    expect((next.nodes['7']!.status.model as { name: string }).name).toBe('Plexi');
  });
});
