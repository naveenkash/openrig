// The fields the MIDI and Automation tables share.
import { fieldClass } from '../ui/classes';
import { useState, type ReactNode } from 'react';
import type { MidiTargetKind, NodeInfo } from '../bridge/types';
import { COMMAND_TARGETS, GLOBAL_TARGETS, type MidiScope, type MidiTargetRef } from '../state/midi';
import { Dropdown } from '../components/Dropdown';

export const CURVES = [
  [0, 'Slow start'],
  [2.5, 'Gentle'],
  [5, 'Linear'],
  [7.5, 'Quick'],
  [10, 'Fast start'],
] as const;

export const isSwitch = (t: MidiTargetKind) => t === 'bypass' || t === 'slot' || t === 'command';

export const nearestCurve = (c: number) => CURVES.reduce((best, [v]) => (Math.abs(v - c) < Math.abs(best - c) ? v : best), 5 as number);

interface TargetOption {
  group: string;
  label: string;
  target: MidiTargetRef;
}

export function targetOptions(nodes: NodeInfo[], scope: MidiScope, mixerId?: number): TargetOption[] {
  const out: TargetOption[] = [];
  if (scope === 'global') {
    for (let s = 1; s <= 12; s++) out.push({ group: 'Stomp slots', label: `Slot ${s} On/Off`, target: { target: 'slot', slot: s } });
    out.push({ group: 'Pedals', label: 'Wah Pedal', target: { target: 'pedal', id: 'wah' } });
    out.push({ group: 'Pedals', label: 'Volume Pedal', target: { target: 'pedal', id: 'volume' } });
    for (const c of COMMAND_TARGETS) out.push({ group: 'Presets', label: c.name, target: { target: 'command', id: c.id } });
    for (const g of GLOBAL_TARGETS) out.push({ group: 'Global', label: g.name, target: { target: 'global', id: g.id } });
  }
  // Gear in this preset. (Global assignments to gear follow its node.)
  for (const n of nodes) {
    const group = n.id === mixerId ? 'Mixer' : n.name;
    if (n.id !== mixerId) out.push({ group, label: 'On/Off', target: { target: 'bypass', node: n.id } });
    for (const p of n.params) if (p.kind !== 'choice') out.push({ group, label: p.name, target: { target: 'param', node: n.id, id: p.id } });
  }
  return out;
}

// A number box that commits on Enter or when it loses focus, so typing
// "64" is one edit (and one undo step), not two.
export function NumberField({
  value,
  min,
  max,
  label,
  suffix,
  onCommit,
}: {
  value: number;
  min: number;
  max: number;
  label: string;
  suffix?: string;
  onCommit: (v: number) => void;
}) {
  const [text, setText] = useState<string | null>(null);
  const commit = () => {
    if (text === null) return;
    const n = Math.round(Number(text));
    setText(null);
    if (Number.isFinite(n)) {
      const v = Math.min(max, Math.max(min, n));
      if (v !== value) onCommit(v);
    }
  };
  return (
    <span className={`midiNumber group/midiNumber in-[.midiTableCc]:w-48 relative block ${suffix ? 'is-suffixed' : ''}`}>
      <input
        className={fieldClass}
        inputMode="numeric"
        aria-label={label}
        value={text ?? String(Math.round(value))}
        onChange={(e) => setText(e.target.value.replace(/[^0-9]/g, ''))}
        onBlur={commit}
        onKeyDown={(e) => {
          if (e.key === 'Enter') commit();
          if (e.key === 'Escape' && text !== null) {
            e.stopPropagation();
            setText(null);
          }
        }}
      />
      {suffix && <span className="absolute right-7 top-[50%] [transform:translateY(-50%)] text-[11px] text-faint pointer-events-none">{suffix}</span>}
    </span>
  );
}

export function Select({ value, label, onChange, children }: { value: number; label: string; onChange: (v: number) => void; children: ReactNode }) {
  return (
    <Dropdown className={fieldClass} aria-label={label} value={value} onChange={(e) => onChange(Number(e.target.value))}>
      {children}
    </Dropdown>
  );
}
