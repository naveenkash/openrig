// MIDI (F24): bindings, learn and a pretend controller.
import type { MidiBinding, MidiState } from '../types';
import { commands, emit } from './host';
import { preset, pushSession } from './session';

// MIDI (F24): bindings, learn and a pretend controller.
export let midiCount = 0;
export const midiState: MidiState = {
  global: [],
  preset: [],
  programs: { '0': 'factory/amber-crunch' },
  programChannel: 0,
  learning: false,
  automation: [],
  // The preview is the standalone app; "?plugin" shows it as a plugin would look.
  hosted: window.location.search.includes('plugin'),
  live: {
    switches: [80, 81, 82, 83].map((number) => ({ kind: 'cc' as const, number })),
    channel: 0,
    momentary: true,
    holds: true,
    holdMs: 600,
    expressionCc: 11,
    expressionMin: 0,
    expressionMax: 127,
    expressionTarget: 'auto',
  },
};
let learnTimer = 0;

export function midiActivity() {
  midiCount += 1;
}
export const midiJson = () => JSON.parse(JSON.stringify(midiState)) as MidiState;
commands.getMidi = () => ({ ok: true, midi: midiJson() });
commands.setMidi = (a) => {
  if (Array.isArray(a.global)) midiState.global = a.global as MidiBinding[];
  if (Array.isArray(a.preset)) midiState.preset = a.preset as MidiBinding[];
  if (Array.isArray(a.automation)) midiState.automation = a.automation as MidiState['automation'];
  if (a.programs && typeof a.programs === 'object') midiState.programs = a.programs as Record<string, string>;
  if (typeof a.programChannel === 'number') midiState.programChannel = a.programChannel;
  if (a.live && typeof a.live === 'object') midiState.live = { ...midiState.live!, ...(a.live as object) };
  emit('midi', midiJson());
  return { ok: true, midi: midiJson() };
};
// Learn: the pretend controller answers with a CC after a moment.
commands.midiLearn = (a) => {
  const scope = a.scope === 'global' ? 'global' : 'preset';
  const binding = a.binding as MidiBinding;
  if (!binding || !['param', 'bypass', 'global', 'command', 'slot', 'pedal'].includes(binding.target)) return { ok: false, error: 'Unknown MIDI target' };
  window.clearTimeout(learnTimer);
  midiState.learning = true;
  emit('midi', midiJson());
  learnTimer = window.setTimeout(() => {
    midiCount += 1;
    const same = (b: MidiBinding) =>
      b.target === binding.target && (b.node ?? 0) === (binding.node ?? 0) && (b.id ?? '') === (binding.id ?? '') && (b.slot ?? 0) === (binding.slot ?? 0);
    const latch = binding.target === 'bypass' || binding.target === 'slot';
    const learned: MidiBinding = { ...binding, latch, cc: 20 + ((midiCount * 7) % 30) };
    midiState[scope] = [...midiState[scope].filter((b) => !same(b)), learned];
    midiState.learning = false;
    if (scope === 'preset') preset.modified = true;
    emit('midi', midiJson());
    pushSession();
  }, 1600);
  return { ok: true };
};
commands.cancelMidiLearn = () => {
  window.clearTimeout(learnTimer);
  midiState.learning = false;
  emit('midi', midiJson());
  return { ok: true };
};
