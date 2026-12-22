import { describe, expect, it } from 'vitest';
import type { RecProject } from '../bridge/types';
import { beatSamples, clipAt, fadeGain, formatPosition } from './recTime';

const project = (over: Partial<RecProject> = {}) =>
  ({
    sampleRate: 48000,
    tempo: 120,
    beatsPerBar: 4,
    tracks: [
      {
        clips: [
          { id: 1, source: 'a', start: 0, offset: 0, length: 1000, gainDb: 0, fadeIn: 0, fadeOut: 0, curve: 'smooth' },
          { id: 2, source: 'a', start: 1000, offset: 0, length: 500, gainDb: 0, fadeIn: 0, fadeOut: 0, curve: 'smooth' },
        ],
      },
    ],
    ...over,
  }) as unknown as RecProject;

describe('recorder time', () => {
  it('counts bars, beats and sixteenths from 1', () => {
    const p = project();
    expect(beatSamples(p)).toBe(24000);
    expect(formatPosition(p, 0, 'bars')).toBe('001.1.1');
    expect(formatPosition(p, 24000 * 4, 'bars')).toBe('002.1.1');
    expect(formatPosition(p, 24000 * 5 + 6000, 'bars')).toBe('002.2.2');
    expect(formatPosition(project({ beatsPerBar: 3 }), 24000 * 3, 'bars')).toBe('002.1.1');
  });
  it('shows minutes and seconds', () => {
    expect(formatPosition(project(), 48000 * 61.5, 'time')).toBe('1:01.500');
    expect(formatPosition(project(), 0, 'time')).toBe('0:00.000');
  });
});

describe('recorder clips', () => {
  it('finds the clip under a time, ends exclusive', () => {
    const p = project();
    expect(clipAt(p, 0, 0)?.id).toBe(1);
    expect(clipAt(p, 0, 999)?.id).toBe(1);
    expect(clipAt(p, 0, 1000)?.id).toBe(2);
    expect(clipAt(p, 0, 1500)).toBeUndefined();
    expect(clipAt(p, 3, 0)).toBeUndefined();
  });
  it('draws fades with the engine curves', () => {
    for (const curve of ['linear', 'smooth', 'fast', 'slow'] as const) {
      expect(fadeGain(curve, 0)).toBeCloseTo(0);
      expect(fadeGain(curve, 1)).toBeCloseTo(1);
    }
    expect(fadeGain('linear', 0.5)).toBeCloseTo(0.5);
    expect(fadeGain('smooth', 0.5)).toBeCloseTo(0.5);
    expect(fadeGain('fast', 0.5)).toBeGreaterThan(0.5);
    expect(fadeGain('slow', 0.5)).toBeLessThan(0.5);
  });
});
