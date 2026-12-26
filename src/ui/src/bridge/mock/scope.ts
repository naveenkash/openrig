// The scope panel's readings: a low string through an overdriven amp.
import type { ScopeReading } from '../types';
import { commands } from './host';

const HZ = 110;
let view = 'off';
let ms = 25;

commands.setScope = (a) => {
  view = String(a.view);
  ms = Number(a.ms ?? ms);
  return { ok: true };
};

const string = (seconds: number, level: number) =>
  [1, 0.6, 0.35, 0.2, 0.1].reduce((sum, a, i) => sum + a * Math.sin(2 * Math.PI * HZ * (i + 1) * seconds + i * 0.7), 0) * level * 0.5;

export function scopeReading(t: number, outputGain: number): ScopeReading | undefined {
  if (view === 'off') return undefined;
  const level = 0.12 + 0.1 * Math.abs(Math.sin(t / 25));
  if (view === 'wave') {
    const wave = (shape: (v: number) => number) => Array.from({ length: 480 }, (_, i) => Math.round(shape(string(((i / 480) * ms) / 1000, level)) * 10000));
    return { view, running: true, ms, shift: 0, in: wave((v) => v), out: wave((v) => 0.5 * Math.tanh(9 * v) * outputGain) };
  }
  const hz: [number, number] = [20, 20000];
  // Peaks at the harmonics, falling off by so many dB an octave, over a floor.
  const spectrum = (top: number, fall: number, floor: number) =>
    Array.from({ length: 160 }, (_, i) => {
      const f = hz[0] * (hz[1] / hz[0]) ** (i / 159);
      const harmonic = Math.max(1, Math.round(f / HZ));
      const peak = top - fall * Math.log2(harmonic) - (Math.abs(f - harmonic * HZ) / 5) ** 2;
      return Math.round(Math.max(floor + 3 * Math.random(), peak) * 10);
    });
  return { view: 'spectrum', running: true, hz, in: spectrum(20 * Math.log10(level), 11, -96), out: spectrum(outputGain ? -9 : -120, 7, -84) };
}
