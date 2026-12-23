import { describe, expect, it, vi } from 'vitest';
import type { NodeInfo } from '../bridge/types';
import { fitMic, fitRoom, partDrag, roomIsOn } from './cabParts';

const cab = (values: Record<string, number>) => ({ params: Object.entries(values).map(([id, value]) => ({ id, value })) }) as unknown as NodeInfo;
const writes = (run: (write: (id: string, value: number) => void) => void) => {
  const out: Record<string, number> = {};
  run((id, value) => (out[id] = value));
  return out;
};

describe('fitting parts in the cab room', () => {
  it('switches a muted mic on when a model is put on its stand', () => {
    expect(writes((w) => fitMic(cab({ 'mic2.mute': 1 }), 2, 5, w))).toEqual({ 'mic2.model': 5, 'mic2.mute': 0 });
    expect(writes((w) => fitMic(cab({ 'mic1.mute': 0 }), 1, 3, w))).toEqual({ 'mic1.model': 3 });
  });
  it('makes a chosen room heard, and leaves a level already set alone', () => {
    expect(writes((w) => fitRoom(cab({ 'room.mute': 1, 'room.level': -60 }), 4, w))).toEqual({ 'room.type': 4, 'room.mute': 0, 'room.level': -12 });
    expect(writes((w) => fitRoom(cab({ 'room.mute': 0, 'room.level': -6 }), 1, w))).toEqual({ 'room.type': 1 });
    expect(roomIsOn(cab({ 'room.mute': 0, 'room.level': -6 }))).toBe(true);
  });
});

it('a part is dragged by its picture, held in the middle', () => {
  const picture = { offsetWidth: 62, offsetHeight: 50 };
  const setDragImage = vi.fn();
  partDrag.start(
    {
      currentTarget: { querySelector: (s: string) => (s === '[data-drag-picture]' ? picture : null) },
      dataTransfer: { setData: vi.fn(), setDragImage },
    } as unknown as React.DragEvent,
    'speaker',
    3,
  );
  expect(setDragImage).toHaveBeenCalledWith(picture, 31, 25);
  expect(partDrag.current()).toEqual({ kind: 'speaker', index: 3 });
  partDrag.end();
  expect(partDrag.current()).toBeNull();
});
