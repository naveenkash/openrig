// Pure helpers for the recorder's timeline (no bridge), so tests can load them.
import type { FadeCurve, RecClip, RecProject } from '../bridge/types';

export function beatSamples(p: RecProject) {
  return Math.round((p.sampleRate * 60) / p.tempo);
}

// "12.3.2" (bar, beat, sixteenth) or "1:02.345".
export function formatPosition(p: RecProject, samples: number, mode: 'bars' | 'time') {
  if (mode === 'time') {
    const s = samples / p.sampleRate;
    const m = Math.floor(s / 60);
    return `${m}:${(s - m * 60).toFixed(3).padStart(6, '0')}`;
  }
  const beat = beatSamples(p);
  const beats = Math.floor(samples / beat);
  const bar = Math.floor(beats / p.beatsPerBar) + 1;
  const inBar = (beats % p.beatsPerBar) + 1;
  const sixteenth = Math.floor(((samples % beat) / beat) * 4) + 1;
  return `${String(bar).padStart(3, '0')}.${inBar}.${sixteenth}`;
}

// The clip under a time on a track, if any.
export function clipAt(p: RecProject, track: number, samples: number): RecClip | undefined {
  return p.tracks[track]?.clips.find((c) => samples >= c.start && samples < c.start + c.length);
}

// The fade shapes, as the engine draws them (src/recorder/Project.cpp).
export function fadeGain(curve: FadeCurve, x: number) {
  x = Math.min(1, Math.max(0, x));
  if (curve === 'linear') return x;
  if (curve === 'smooth') return 0.5 - 0.5 * Math.cos(Math.PI * x);
  if (curve === 'fast') return Math.sin(0.5 * Math.PI * x);
  return x * x;
}
