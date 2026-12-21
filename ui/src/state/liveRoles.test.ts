import { describe, expect, it } from 'vitest';
import { comboHint, switchRoles } from './liveRoles';

describe('Live switch roles', () => {
  it('labels holds as the engine maps them', () => {
    expect(switchRoles('preset', true).map(([, hold]) => hold)).toEqual(['Bank ‹', 'Bank ›', 'Tuner', 'Tap tempo']);
    expect(switchRoles('stomp', true).map(([, hold]) => hold)).toEqual(['Preset ‹', 'Preset ›', 'Tuner', 'Tap tempo']);
    expect(switchRoles('looper', true)).toEqual([
      ['Track 1', 'Undo 1'],
      ['Track 2', 'Undo 2'],
      ['Play/Stop', 'Tuner'],
      ['Undo', 'Tap tempo'],
    ]);
    expect(switchRoles('tuner', true).map(([, hold]) => hold)).toEqual(['', '', 'Back', '']);
    expect(switchRoles('tap', true).every(([tap, hold]) => tap === 'Tap' && hold === 'Back')).toBe(true);
  });
  it('has no holds without gestures', () => {
    expect(switchRoles('preset', false).every(([, hold]) => hold === '')).toBe(true);
  });
  it('names the two-switch gestures', () => {
    expect(comboHint('preset')).toContain('3+4 Stomps');
    expect(comboHint('stomp')).toContain('3+4 Presets');
    expect(comboHint('tuner')).toBe('');
  });
});
