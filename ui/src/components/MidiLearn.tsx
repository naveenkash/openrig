// Right-click MIDI Learn (F24), as in the reference app: right-click a knob (or a
// unit's menu for its on/off) and choose MIDI Learn, then move a control on
// the MIDI controller. The control glows until a CC arrives.
import { createContext, useContext, useState, type MouseEvent, type ReactNode } from 'react';
import { automation, bindingsFor, ccLabel, firstFreeHostSlot, hostSlotFor, hostSlotName, midi, sameTarget, useMidi, type MidiTargetRef } from '../state/midi';
import { ContextMenu, type MenuItem } from './ContextMenu';

// The node whose controls are inside: set around a unit's faceplate.
export const MidiNodeContext = createContext<number | null>(null);

export function MidiNode({ id, children }: { id: number; children: ReactNode }) {
  return <MidiNodeContext.Provider value={id}>{children}</MidiNodeContext.Provider>;
}

// The menu entries for a target. Globals are shared by every preset, so
// they're learned into the global map; gear can go either way.
export function midiMenuItems(target: MidiTargetRef, state: ReturnType<typeof useMidi>): MenuItem[] {
  const bound = bindingsFor(state.state, target);
  const items: MenuItem[] = [];
  if (state.learning && sameTarget(state.learning.target, target)) {
    items.push({ label: 'Cancel MIDI Learn', action: () => midi.cancel() });
  } else if (target.target === 'global' || target.target === 'command') {
    items.push({ label: 'MIDI Learn', action: () => midi.learn('global', target) });
  } else {
    items.push({ label: 'MIDI Learn', action: () => midi.learn('preset', target) });
    items.push({ label: 'MIDI Learn for All Presets', action: () => midi.learn('global', target) });
  }
  for (const { scope, binding } of bound)
    items.push({
      label: `Forget ${ccLabel(binding)}${scope === 'global' ? ' (all presets)' : ''}`,
      danger: true,
      action: () => midi.forget(scope, target),
    });
  // In a host: put the control on one of the sixteen automation parameters.
  if (state.state.hosted && (target.target === 'param' || target.target === 'bypass')) {
    const slot = hostSlotFor(state.state, target);
    const free = firstFreeHostSlot(state.state);
    if (slot !== null) items.push({ label: `Remove from ${hostSlotName(slot)} (automation)`, danger: true, action: () => automation.clear(slot) });
    else if (free !== null) items.push({ label: `Automate with ${hostSlotName(free)}`, action: () => automation.assign(free, target) });
    else items.push({ label: 'Automate: all 16 parameters are in use', disabled: true, action: () => {} });
  }
  return items;
}

// For a control: a context-menu handler, whether it's being learned, and
// the menu to render.
export function useMidiLearn(target: MidiTargetRef | null) {
  const state = useMidi();
  const [at, setAt] = useState<{ x: number; y: number } | null>(null);
  const learning = !!target && !!state.learning && sameTarget(state.learning.target, target);
  const bound = !!target && bindingsFor(state.state, target).length > 0;
  const onContextMenu = target
    ? (e: MouseEvent) => {
        e.preventDefault();
        e.stopPropagation();
        setAt({ x: e.clientX, y: e.clientY });
      }
    : undefined;
  const menu = target && at ? <ContextMenu x={at.x} y={at.y} items={midiMenuItems(target, state)} onClose={() => setAt(null)} /> : null;
  return { learning, bound, onContextMenu, menu };
}

// Which target a parameter control drives.
export function useParamTarget(paramId: string): MidiTargetRef | null {
  const node = useContext(MidiNodeContext);
  if (paramId.startsWith('global.')) return { target: 'global', id: paramId };
  return node != null ? { target: 'param', node, id: paramId } : null;
}

// While learning: a banner over the window says what to do.
export function MidiLearnBanner() {
  const state = useMidi();
  if (!state.learning) return null;
  return (
    <div className="learn-banner" role="status">
      <span className="learn-banner__dot" aria-hidden="true" />
      <span>
        <b>MIDI Learn</b> — move a pedal or knob, or press a switch, on your MIDI controller
      </span>
      <button type="button" className="btn btn--small" onClick={() => midi.cancel()}>
        Cancel
      </button>
    </div>
  );
}
