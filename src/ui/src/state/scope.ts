// The scope panel: whether it is open, and the sums behind its drawing.
import { useSyncExternalStore } from 'react';

let open = false;
const listeners = new Set<() => void>();

export function setScopeOpen(next: boolean) {
  if (next === open) return;
  open = next;
  listeners.forEach((fn) => fn());
}

export function useScopeOpen(): boolean {
  return useSyncExternalStore(
    (fn) => {
      listeners.add(fn);
      return () => listeners.delete(fn);
    },
    () => open,
  );
}

export const loudest = (values: number[]) => values.reduce((most, v) => Math.max(most, Math.abs(v)), 0);

// How much of full scale fills the wave's height. It steps up at once, so
// nothing is cut off, and down only once the wave has been small for a while.
const RANGES = [0.05, 0.1, 0.25, 0.5, 1, 2, 4, 10];
const SMALL_FOR = 30; // readings, 30 a second

export interface WaveRange {
  range: number;
  smallFor: number;
}

export function nextRange({ range, smallFor }: WaveRange, peak: number): WaveRange {
  const fits = RANGES.find((r) => peak <= r * 0.95) ?? RANGES.at(-1)!;
  if (fits > range) return { range: fits, smallFor: 0 };
  if (fits === range) return { range, smallFor: 0 };
  return smallFor + 1 >= SMALL_FOR ? { range: fits, smallFor: 0 } : { range, smallFor: smallFor + 1 };
}

// The spectrum rises at once and falls back slowly, so it can be read.
const FALL_DB = 1.5; // a reading

export const settle = (shown: number[], next: number[]) => (shown.length === next.length ? next.map((v, i) => Math.max(v, shown[i]! - FALL_DB)) : next);

// Where a frequency is, 0 at the left end and 1 at the right.
export const placeOfHz = (hz: number, [low, high]: [number, number]) => Math.log(hz / low) / Math.log(high / low);
