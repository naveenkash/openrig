// Tuner settings (F20 Advanced): reference A4, transposition, temperament
// and its root. Kept by the engine; shared by every view that shows them.
import { useEffect, useState } from 'react';
import { backend } from '../bridge/backend';
import type { TunerSettings } from '../bridge/types';

export const TEMPERAMENTS = ['Equal', 'Pythagorean', 'Just Major', 'Meantone', 'Kirnberger III', 'Werckmeister III', 'Young', 'Kellner'];
export const NOTE_NAMES = ['C', 'C♯', 'D', 'E♭', 'E', 'F', 'F♯', 'G', 'A♭', 'A', 'B♭', 'B'];

const fallback: TunerSettings = { reference: 440, transpose: 0, temperament: 0, root: 0 };
let current: TunerSettings | null = null;
const listeners = new Set<(s: TunerSettings) => void>();

export function useTunerSettings(): [TunerSettings, (change: Partial<TunerSettings>) => void] {
  const [value, setValue] = useState<TunerSettings>(current ?? fallback);
  useEffect(() => {
    listeners.add(setValue);
    if (!current)
      void backend.invoke('getTunerSettings').then((r) => {
        if (!r.ok) return;
        current = r.settings as TunerSettings;
        listeners.forEach((fn) => fn(current!));
      });
    return () => void listeners.delete(setValue);
  }, []);
  const update = (change: Partial<TunerSettings>) => {
    const next = { ...(current ?? fallback), ...change };
    current = next;
    listeners.forEach((fn) => fn(next));
    void backend.invoke('setTunerSettings', next).then((r) => {
      if (!r.ok) return;
      current = r.settings as TunerSettings; // clamped by the engine
      listeners.forEach((fn) => fn(current!));
    });
  };
  return [value, update];
}

// "Standard", "Half step down (E♭)", ...: what a guitar tuned that way
// calls its low string. Transpose -1 means the strings sound a half step
// below their names.
export function transposeLabel(semis: number): string {
  if (semis === 0) return 'Standard (concert)';
  const low = NOTE_NAMES[(((4 + semis) % 12) + 12) % 12];
  const steps: Record<number, string> = { 1: 'Half step', 2: 'Whole step', 3: '1½ steps', 4: 'Two steps', 5: '2½ steps' };
  const amount = steps[Math.abs(semis)] ?? `${Math.abs(semis)} semitones`;
  return `${amount} ${semis < 0 ? 'down' : 'up'} (${low})`;
}
