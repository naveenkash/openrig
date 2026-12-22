// MIDI control (F24): the global and preset bindings, the program-change
// table and MIDI learn. Kept outside React state, like the meters: every
// component that shows a binding reads the same store.
import { useSyncExternalStore } from 'react';
import { backend } from '../bridge/backend';
import type { HostBinding, MidiBinding, MidiState, RigSnapshot } from '../bridge/types';

export type MidiScope = 'preset' | 'global';
export type MidiTargetRef = Pick<MidiBinding, 'target' | 'node' | 'id' | 'slot'>;

interface Store {
  state: MidiState;
  // What the user asked to learn, while learning: the control it belongs
  // to glows until a CC arrives.
  learning: { scope: MidiScope; target: MidiTargetRef } | null;
}

let store: Store = { state: { global: [], preset: [], programs: {}, programChannel: 0, learning: false }, learning: null };
let loaded = false;
const listeners = new Set<() => void>();
const emit = () => listeners.forEach((fn) => fn());

function accept(state: MidiState) {
  store = { state, learning: state.learning ? store.learning : null };
  emit();
}

backend.on('midi', (payload) => accept(payload as MidiState));

function subscribe(fn: () => void) {
  listeners.add(fn);
  if (!loaded) {
    loaded = true;
    void backend.invoke('getMidi').then((r) => r.ok && accept(r.midi as MidiState));
  }
  return () => listeners.delete(fn);
}

export function useMidi(): Store {
  return useSyncExternalStore(subscribe, () => store);
}

export const defaultBinding: Omit<MidiBinding, keyof MidiTargetRef> = { cc: 0, channel: 0, min: 0, max: 100, curve: 5, latch: false };

export function sameTarget(a: MidiTargetRef, b: MidiTargetRef) {
  return a.target === b.target && (a.node ?? 0) === (b.node ?? 0) && (a.id ?? '') === (b.id ?? '') && (a.slot ?? 0) === (b.slot ?? 0);
}

export const midi = {
  learn(scope: MidiScope, target: MidiTargetRef) {
    store = { ...store, learning: { scope, target } };
    emit();
    void backend.invoke('midiLearn', { scope, binding: { ...defaultBinding, ...target } });
  },
  cancel() {
    store = { ...store, learning: null };
    emit();
    void backend.invoke('cancelMidiLearn');
  },
  async set(change: Partial<Pick<MidiState, 'global' | 'preset' | 'programs' | 'programChannel' | 'live' | 'automation'>>) {
    const r = await backend.invoke('setMidi', change);
    if (r.ok) accept(r.midi as MidiState);
  },
  // Drops the bindings to this target from one scope.
  forget(scope: MidiScope, target: MidiTargetRef) {
    const list = store.state[scope].filter((b) => !sameTarget(b, target));
    void midi.set({ [scope]: list });
  },
};

// Host automation: sixteen parameters the host sees, each assigned to a control.
export const HOST_SLOTS = 16;
export const hostSlotName = (slot: number) => `Param ${slot + 1}`;
const isHostTarget = (b: HostBinding, t: MidiTargetRef) => b.node === t.node && (t.target === 'bypass' ? !!b.bypass : !b.bypass && b.id === t.id);

// The host parameter a control is assigned to, if any.
export function hostSlotFor(state: MidiState, target: MidiTargetRef): number | null {
  if (target.target !== 'param' && target.target !== 'bypass') return null;
  return (state.automation ?? []).find((b) => isHostTarget(b, target))?.slot ?? null;
}

export function firstFreeHostSlot(state: MidiState): number | null {
  const used = new Set((state.automation ?? []).map((b) => b.slot));
  for (let s = 0; s < HOST_SLOTS; s++) if (!used.has(s)) return s;
  return null;
}

export const automation = {
  // Assigns a control to a host parameter; a control has one parameter and
  // a parameter one control, so either's old assignment goes.
  assign(slot: number, target: MidiTargetRef) {
    if (target.node == null || (target.target !== 'param' && target.target !== 'bypass')) return;
    const entry: HostBinding = target.target === 'bypass' ? { slot, node: target.node, bypass: true } : { slot, node: target.node, id: target.id };
    const rest = (store.state.automation ?? []).filter((b) => b.slot !== slot && !isHostTarget(b, target));
    void midi.set({ automation: [...rest, entry].sort((a, b) => a.slot - b.slot) });
  },
  clear(slot: number) {
    void midi.set({ automation: (store.state.automation ?? []).filter((b) => b.slot !== slot) });
  },
  clearAll() {
    void midi.set({ automation: [] });
  },
  // Swaps a parameter with its neighbour, so an assignment can change number
  // without being made again.
  move(slot: number, by: -1 | 1) {
    const to = slot + by;
    if (to < 0 || to >= HOST_SLOTS) return;
    const list = (store.state.automation ?? []).map((b) => (b.slot === slot ? { ...b, slot: to } : b.slot === to ? { ...b, slot } : b));
    void midi.set({ automation: list.sort((a, b) => a.slot - b.slot) });
  },
};

export function describeHostBinding(b: HostBinding, rig: RigSnapshot | null): string {
  return describeTarget(b.bypass ? { target: 'bypass', node: b.node } : { target: 'param', node: b.node, id: b.id }, rig);
}

// The bindings to a target, preset ones first.
export function bindingsFor(state: MidiState, target: MidiTargetRef): { scope: MidiScope; binding: MidiBinding }[] {
  return [
    ...state.preset.filter((b) => sameTarget(b, target)).map((binding) => ({ scope: 'preset' as const, binding })),
    ...state.global.filter((b) => sameTarget(b, target)).map((binding) => ({ scope: 'global' as const, binding })),
  ];
}

export const GLOBAL_TARGETS: { id: string; name: string }[] = [
  { id: 'global.inputTrim', name: 'Input Level' },
  { id: 'global.outputLevel', name: 'Output Level' },
  { id: 'global.tuner', name: 'Tuner On/Off' },
  { id: 'global.tunerMute', name: 'Tuner Mute' },
];
export const COMMAND_TARGETS: { id: string; name: string }[] = [
  { id: 'preset.next', name: 'Next Preset' },
  { id: 'preset.prev', name: 'Previous Preset' },
  { id: 'preset.browse', name: 'Browse Presets (encoder, 1 / 127)' },
  { id: 'preset.browse.offset', name: 'Browse Presets (encoder, 65 / 63)' },
  { id: 'preset.browse.sign', name: 'Browse Presets (encoder, 1 / 65)' },
  { id: 'ab.toggle', name: 'A/B Switch' },
  { id: 'tempo.tap', name: 'Tap Tempo' },
  { id: 'metronome.toggle', name: 'Metronome On/Off' },
  { id: 'looper.track1', name: 'Looper Track 1' },
  { id: 'looper.track2', name: 'Looper Track 2' },
  { id: 'looper.stop1', name: 'Looper Stop Track 1' },
  { id: 'looper.stop2', name: 'Looper Stop Track 2' },
  { id: 'looper.undo1', name: 'Looper Undo Track 1' },
  { id: 'looper.undo2', name: 'Looper Undo Track 2' },
  { id: 'looper.playStop', name: 'Looper Play/Stop All' },
  { id: 'looper.clearAll', name: 'Looper Clear All' },
  { id: 'recorder.playStop', name: 'Recorder Play/Stop' },
  { id: 'recorder.record', name: 'Recorder Record' },
  { id: 'recorder.stop', name: 'Recorder Stop' },
  { id: 'recorder.rewind', name: 'Recorder Rewind' },
];

// "Overdrive › Drive", "Slot 3 On/Off", "Next Preset"...
export function describeTarget(b: MidiTargetRef, rig: RigSnapshot | null): string {
  switch (b.target) {
    case 'param': {
      const node = rig?.nodes[String(b.node)];
      const param = node?.params.find((p) => p.id === b.id);
      return node ? `${node.name} › ${param?.name ?? b.id}` : `Missing gear › ${b.id}`;
    }
    case 'bypass': {
      const node = rig?.nodes[String(b.node)];
      return `${node?.name ?? 'Missing gear'} › On/Off`;
    }
    case 'slot':
      return `Stomp Slot ${b.slot} › On/Off`;
    case 'pedal':
      return b.id === 'wah' ? 'Wah Pedal' : 'Volume Pedal';
    case 'global':
      return GLOBAL_TARGETS.find((g) => g.id === b.id)?.name ?? b.id ?? '';
    case 'command':
      return COMMAND_TARGETS.find((c) => c.id === b.id)?.name ?? b.id ?? '';
  }
}

export const ccLabel = (b: MidiBinding) => `CC ${b.cc}${b.channel ? ` · Ch ${b.channel}` : ''}`;
