import { describe, expect, it } from 'vitest';
import type { NodeInfo } from '../bridge/types';
import { fitMic, fitRoom, roomIsOn } from './cabParts';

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
