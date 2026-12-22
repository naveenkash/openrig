// What the footswitches do in each Live mode, for the pads' labels. Pure,
// so tests can load it; mirrors engine/LiveController.
import type { LiveModeName } from '../bridge/types';

// What each switch does in a mode: [tap, hold] labels.
export function switchRoles(mode: LiveModeName, gestures: boolean): [string, string][] {
  const holds = (a: string, b: string) => [a, b, 'Tuner', 'Tap tempo'];
  const h =
    mode === 'preset'
      ? holds('Bank ‹', 'Bank ›')
      : mode === 'stomp'
        ? holds('Preset ‹', 'Preset ›')
        : mode === 'looper'
          ? holds('Undo 1', 'Undo 2')
          : ['', '', '', ''];
  const taps =
    mode === 'looper'
      ? ['Track 1', 'Track 2', 'Play/Stop', 'Undo']
      : mode === 'tuner'
        ? ['Back', 'Back', 'Back', 'Back']
        : mode === 'tap'
          ? ['Tap', 'Tap', 'Tap', 'Tap']
          : ['', '', '', ''];
  return taps.map((t, i) => [t, gestures ? (mode === 'tap' ? 'Back' : mode === 'tuner' && i === 2 ? 'Back' : h[i]!) : '']);
}

export function comboHint(mode: LiveModeName): string {
  if (mode === 'preset') return '1+2 Looper · 3+4 Stomps';
  if (mode === 'stomp') return '1+2 Looper · 3+4 Presets';
  if (mode === 'looper') return '1+2 Back · 3+4 Switch row';
  return '';
}
