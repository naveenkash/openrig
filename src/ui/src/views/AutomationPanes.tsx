// The Automation tab: what the host's sixteen parameters drive.
import {
  autoItemClass,
  autoPaneClass,
  autoPaneHeadClass,
  autoPaneListClass,
  btnClass,
  iconBtnClass,
  midiPanelLeadClass,
  selectorCaretClass,
} from '../ui/classes';
import { useState } from 'react';
import type { HostBinding } from '../bridge/types';
import {
  automation,
  describeHostBinding,
  firstFreeHostSlot,
  HOST_SLOTS,
  hostSlotFor,
  hostSlotName,
  sameTarget,
  useMidi,
  type MidiTargetRef,
} from '../state/midi';
import { useRig } from '../state/rig';
import { ChevronIcon, PlusIcon, TrashIcon } from '../components/icons';
import { targetOptions } from './MidiFields';

// Host automation, as two panes: the rig's controls on the left and the
// sixteen parameters the host sees on the right. Pick one of each and Add.
export function AutomationPanes({ list }: { list: HostBinding[] }) {
  const rig = useRig();
  const { state } = useMidi();
  const nodes = Object.values(rig.rig?.nodes ?? {});
  const options = targetOptions(nodes, 'preset', rig.mixer?.id);
  const groups = [...new Set(options.map((o) => o.group))];
  const [picked, setPicked] = useState<MidiTargetRef | null>(null);
  const [slot, setSlot] = useState<number>(() => firstFreeHostSlot(state) ?? 0);
  const [closed, setClosed] = useState<Set<string>>(new Set());
  const bySlot = new Map(list.map((b) => [b.slot, b]));
  const add = () => {
    if (!picked) return;
    automation.assign(slot, picked);
    // On to the next free parameter, ready for the next control.
    for (let s = 1; s <= HOST_SLOTS; s++) {
      const next = (slot + s) % HOST_SLOTS;
      if (!bySlot.has(next)) return setSlot(next);
    }
  };
  const toggle = (g: string) =>
    setClosed((prev) => {
      const next = new Set(prev);
      if (!next.delete(g)) next.add(g);
      return next;
    });
  return (
    <>
      <p className={midiPanelLeadClass}>
        Your DAW sees sixteen parameters, Param 1 to Param 16. Choose a control on the left and a parameter on the right, then Add: the parameter’s automation
        lane then moves that control. Assignments are saved with the project and with the preset.
      </p>
      <div className="grid grid-cols-[minmax(0,1fr)_116px_minmax(0,1fr)] gap-12 flex-1 min-h-0">
        <div className={autoPaneClass}>
          <div className={autoPaneHeadClass}>Rig controls</div>
          <div className={autoPaneListClass} role="listbox" aria-label="Rig controls">
            {groups.map((g) => (
              <div key={g} className="flex flex-col gap-1">
                <button
                  type="button"
                  className="flex items-center gap-7 px-8 pt-6 pb-4 [background:none] border-0 cursor-pointer text-left text-[11px] font-bold tracking-[0.08em] uppercase text-muted hover:text-ink"
                  aria-expanded={!closed.has(g)}
                  onClick={() => toggle(g)}
                >
                  <span className={`${selectorCaretClass} ${closed.has(g) ? '' : 'is-open'}`} aria-hidden="true" />
                  {g}
                </button>
                {!closed.has(g) &&
                  options
                    .filter((o) => o.group === g)
                    .map((o) => {
                      const at = hostSlotFor(state, o.target);
                      const on = !!picked && sameTarget(picked, o.target);
                      return (
                        <button
                          key={`${o.target.target}:${o.target.node}:${o.target.id ?? ''}`}
                          type="button"
                          role="option"
                          aria-selected={on}
                          className={`${autoItemClass} ${on ? 'is-on' : ''}`}
                          onClick={() => setPicked(o.target)}
                          onDoubleClick={() => {
                            setPicked(o.target);
                            automation.assign(slot, o.target);
                          }}
                        >
                          <span>{o.label}</span>
                          {at !== null && (
                            <span className="text-[10.5px] font-bold tracking-[0.04em] text-[#f2c14e] whitespace-nowrap">{hostSlotName(at)}</span>
                          )}
                        </button>
                      );
                    })}
              </div>
            ))}
          </div>
        </div>
        <div className="autoMid flex flex-col justify-center gap-8">
          <button
            type="button"
            className={`${btnClass} is-accent is-icon`}
            disabled={!picked}
            title={picked ? `Assign the chosen control to ${hostSlotName(slot)}` : 'Choose a control on the left first'}
            onClick={add}
          >
            <PlusIcon />
            Add
          </button>
          <button
            type="button"
            className={`${btnClass} is-icon`}
            disabled={!bySlot.has(slot)}
            title={`Free ${hostSlotName(slot)}`}
            onClick={() => automation.clear(slot)}
          >
            <TrashIcon />
            Remove
          </button>
          <button type="button" className={btnClass} disabled={list.length === 0} title="Free all sixteen parameters" onClick={() => automation.clearAll()}>
            Remove All
          </button>
          <div className="autoMidMove flex justify-center gap-6 mt-6">
            <button
              type="button"
              className={iconBtnClass}
              aria-label="Move up"
              title="Move this assignment to the parameter above"
              disabled={!bySlot.has(slot) || slot === 0}
              onClick={() => {
                automation.move(slot, -1);
                setSlot(slot - 1);
              }}
            >
              <ChevronIcon dir="up" />
            </button>
            <button
              type="button"
              className={iconBtnClass}
              aria-label="Move down"
              title="Move this assignment to the parameter below"
              disabled={!bySlot.has(slot) || slot === HOST_SLOTS - 1}
              onClick={() => {
                automation.move(slot, 1);
                setSlot(slot + 1);
              }}
            >
              <ChevronIcon dir="down" />
            </button>
          </div>
        </div>
        <HostSlots bySlot={bySlot} slot={slot} onSlot={setSlot} />
      </div>
    </>
  );
}

// The host's sixteen parameters and what each drives.
function HostSlots({ bySlot, slot, onSlot }: { bySlot: Map<number, HostBinding>; slot: number; onSlot: (slot: number) => void }) {
  const { rig } = useRig();
  return (
    <div className={autoPaneClass}>
      <div className={autoPaneHeadClass}>DAW automation</div>
      <div className={autoPaneListClass} role="listbox" aria-label="DAW automation parameters">
        {Array.from({ length: HOST_SLOTS }, (_, s) => {
          const b = bySlot.get(s);
          return (
            <button
              key={s}
              type="button"
              role="option"
              aria-selected={slot === s}
              className={`${autoItemClass} is-slot ${slot === s ? 'is-on' : ''} ${b ? 'is-set' : ''}`}
              onClick={() => onSlot(s)}
            >
              <span className="flex-none w-62 tabular-nums font-bold text-faint group-[.is-slot.is-set]/autoItem:text-[#f2c14e]">{hostSlotName(s)}</span>
              <span className="truncate min-w-0 text-faint group-[.is-slot.is-set]/autoItem:text-ink group-[.is-slot.is-set]/autoItem:font-semibold">
                {b ? describeHostBinding(b, rig) : '—'}
              </span>
            </button>
          );
        })}
      </div>
    </div>
  );
}
