// The MIDI control panel (F24), opened from the Bottom Bar's MIDI button.
// Like the reference app's MIDI window: a list of controller assignments for this
// preset and for all presets, each with its CC, channel, range, curve and
// mode, plus the program-change table that picks presets by number.
import {
  autoItemClass,
  autoPaneClass,
  autoPaneHeadClass,
  autoPaneListClass,
  btnClass,
  fieldClass,
  iconBtnClass,
  midiPanelLeadClass,
  midiTableRowClass,
  segBtnClass,
  segClass,
  selectorCaretClass,
} from '../ui/classes';
import { useState, type ReactNode } from 'react';
import type { HostBinding, MidiBinding, MidiTargetKind, NodeInfo } from '../bridge/types';
import { Modal } from '../components/Modal';
import {
  automation,
  COMMAND_TARGETS,
  defaultBinding,
  describeHostBinding,
  describeTarget,
  firstFreeHostSlot,
  GLOBAL_TARGETS,
  HOST_SLOTS,
  hostSlotFor,
  hostSlotName,
  midi,
  sameTarget,
  useMidi,
  type MidiScope,
  type MidiTargetRef,
} from '../state/midi';
import { useRig } from '../state/rig';
import { usePresetList } from '../state/usePresetList';
import { ChevronIcon, LearnIcon, PlusIcon, TrashIcon } from '../components/icons';
import { Dropdown } from '../components/Dropdown';

type Tab = MidiScope | 'programs' | 'automation';

export function MidiPanel({ onClose }: { onClose: () => void }) {
  const [tab, setTab] = useState<Tab>('preset');
  const { state, learning } = useMidi();
  return (
    <Modal
      title={state.hosted ? 'MIDI Control & Automation' : 'MIDI Control'}
      onClose={onClose}
      width={820}
      footer={
        <>
          <span className="mr-auto text-[11.5px] text-faint [&_b]:text-muted">
            {tab === 'automation' ? (
              <>
                Tip: right-click any knob or fader and choose <b>Automate</b>.
              </>
            ) : (
              <>
                Tip: right-click any knob or fader, or a unit’s menu, and choose <b>MIDI Learn</b>.
              </>
            )}
          </span>
          <button type="button" className={`${btnClass} is-accent`} onClick={onClose}>
            Done
          </button>
        </>
      }
    >
      <div className="flex flex-col gap-12 min-h-420">
        <div className={`${segClass} is-inline midiPanelTabs self-start`} role="tablist">
          {(
            [
              ['preset', `This Preset (${state.preset.length})`],
              ['global', `All Presets (${state.global.length})`],
              ['programs', 'Program Change'],
              ...(state.hosted ? [['automation', `Automation (${state.automation?.length ?? 0})`]] : []),
            ] as [Tab, string][]
          ).map(([id, label]) => (
            <button
              key={id}
              type="button"
              role="tab"
              aria-selected={tab === id}
              className={`${segBtnClass} ${tab === id ? 'is-on' : ''}`}
              onClick={() => setTab(id)}
            >
              {label}
            </button>
          ))}
        </div>
        {tab === 'programs' ? (
          <ProgramTable />
        ) : tab === 'automation' ? (
          <AutomationPanes list={state.automation ?? []} />
        ) : (
          <BindingTable scope={tab} list={state[tab]} learningTarget={learning?.scope === tab ? learning.target : null} />
        )}
      </div>
    </Modal>
  );
}

const CURVES = [
  [0, 'Slow start'],
  [2.5, 'Gentle'],
  [5, 'Linear'],
  [7.5, 'Quick'],
  [10, 'Fast start'],
] as const;

function BindingTable({ scope, list, learningTarget }: { scope: MidiScope; list: MidiBinding[]; learningTarget: MidiTargetRef | null }) {
  const rig = useRig();
  const replace = (i: number, change: Partial<MidiBinding>) => void midi.set({ [scope]: list.map((b, j) => (j === i ? { ...b, ...change } : b)) });
  const remove = (i: number) => void midi.set({ [scope]: list.filter((_, j) => j !== i) });
  return (
    <>
      <p className={midiPanelLeadClass}>
        {scope === 'preset'
          ? 'Assignments saved with this preset. They follow the gear they control.'
          : 'Assignments that work in every preset: footswitches for stomp slots, preset changes, levels and the tuner.'}
      </p>
      <div
        className="flex flex-col rounded-[8px] overflow-hidden [background:var(--well)] [box-shadow:var(--recess)] [border:1px_solid_#000]"
        role="table"
        aria-label={scope === 'preset' ? 'Preset assignments' : 'Global assignments'}
      >
        <div className={`${midiTableRowClass} is-head`} role="row">
          {['Control', 'CC', 'Channel', 'Min', 'Max', 'Curve', 'Mode', ''].map((h, i) => (
            <span key={i} role="columnheader">
              {h}
            </span>
          ))}
        </div>
        {list.length === 0 && (
          <div className="py-26 px-16 text-center text-faint text-[12px] [border-top:1px_solid_rgba(0,0,0,0.6)]">
            No assignments yet. Add one below, or use MIDI Learn on a control.
          </div>
        )}
        {list.map((b, i) => {
          const learningThis = !!learningTarget && sameTarget(learningTarget, b);
          return (
            <div key={i} className={`${midiTableRowClass} ${learningThis ? 'is-learning' : ''}`} role="row">
              <span className="truncate text-[12.5px] font-semibold text-ink" title={describeTarget(b, rig.rig)}>
                {describeTarget(b, rig.rig)}
              </span>
              <span className="midiTableCc flex gap-5">
                <NumberField value={b.cc} min={0} max={127} label="CC number" onCommit={(cc) => replace(i, { cc })} />
                <button
                  type="button"
                  className={`${btnClass} is-small is-icon flex-1 [&&&]:py-0 [&&&]:px-6 ${learningThis ? 'is-on' : ''}`}
                  title={learningThis ? 'Waiting for a control to move. Click to cancel' : 'Learn: then move the knob or pedal on your controller'}
                  onClick={() => (learningThis ? midi.cancel() : midi.learn(scope, b))}
                >
                  <LearnIcon />
                  {learningThis ? 'Waiting…' : 'Learn'}
                </button>
              </span>
              <Select value={b.channel} label="Channel" onChange={(channel) => replace(i, { channel })}>
                <option value={0}>Any</option>
                {Array.from({ length: 16 }, (_, c) => (
                  <option key={c} value={c + 1}>
                    {c + 1}
                  </option>
                ))}
              </Select>
              <NumberField value={b.min} min={0} max={100} label="Minimum %" suffix="%" onCommit={(min) => replace(i, { min })} />
              <NumberField value={b.max} min={0} max={100} label="Maximum %" suffix="%" onCommit={(max) => replace(i, { max })} />
              <Select value={nearestCurve(b.curve)} label="Curve" onChange={(curve) => replace(i, { curve })}>
                {CURVES.map(([v, name]) => (
                  <option key={v} value={v}>
                    {name}
                  </option>
                ))}
              </Select>
              <Select value={b.latch ? 1 : 0} label="Mode" onChange={(v) => replace(i, { latch: v === 1 })}>
                <option value={0}>{isSwitch(b.target) ? 'Momentary' : 'Continuous'}</option>
                <option value={1}>Toggle</option>
              </Select>
              <button
                type="button"
                className={`${iconBtnClass} [&&]:size-24 [&&]:text-faint [&&]:hover:text-[#ff8a8a]`}
                aria-label={`Remove ${describeTarget(b, rig.rig)}`}
                title="Remove this assignment"
                onClick={() => remove(i)}
              >
                <TrashIcon />
              </button>
            </div>
          );
        })}
      </div>
      <AddBinding scope={scope} list={list} />
    </>
  );
}

// Host automation, as two panes: the rig's controls on the left and the
// sixteen parameters the host sees on the right. Pick one of each and Add.
function AutomationPanes({ list }: { list: HostBinding[] }) {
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
                  onClick={() => setSlot(s)}
                >
                  <span className="flex-none w-62 tabular-nums font-bold text-faint group-[.is-slot.is-set]/autoItem:text-[#f2c14e]">{hostSlotName(s)}</span>
                  <span className="truncate min-w-0 text-faint group-[.is-slot.is-set]/autoItem:text-ink group-[.is-slot.is-set]/autoItem:font-semibold">
                    {b ? describeHostBinding(b, rig.rig) : '—'}
                  </span>
                </button>
              );
            })}
          </div>
        </div>
      </div>
    </>
  );
}

const isSwitch = (t: MidiTargetKind) => t === 'bypass' || t === 'slot' || t === 'command';
const nearestCurve = (c: number) => CURVES.reduce((best, [v]) => (Math.abs(v - c) < Math.abs(best - c) ? v : best), 5 as number);

// Pick a control and add it, then learn its CC.
function AddBinding({ scope, list }: { scope: MidiScope; list: MidiBinding[] }) {
  const rig = useRig();
  const nodes = Object.values(rig.rig?.nodes ?? {});
  const options = targetOptions(nodes, scope, rig.mixer?.id);
  const [choice, setChoice] = useState(0);
  const pick = options[Math.min(choice, options.length - 1)];
  const add = (learn: boolean) => {
    if (!pick) return;
    const binding: MidiBinding = { ...defaultBinding, ...pick.target, latch: isSwitch(pick.target.target) };
    void midi.set({ [scope]: [...list.filter((b) => !sameTarget(b, binding)), binding] }).then(() => learn && midi.learn(scope, pick.target));
  };
  const groups = [...new Set(options.map((o) => o.group))];
  return (
    <div className="flex items-center gap-8">
      <span className="font-display text-[12px] font-bold tracking-[0.14em] uppercase text-faint">Add</span>
      <Dropdown
        className={`${fieldClass} flex-1 [&&]:py-5 [&&]:px-8`}
        aria-label="Control to assign"
        value={choice}
        onChange={(e) => setChoice(Number(e.target.value))}
      >
        {groups.map((g) => (
          <optgroup key={g} label={g}>
            {options.map((o, i) =>
              o.group === g ? (
                <option key={i} value={i}>
                  {o.label}
                </option>
              ) : null,
            )}
          </optgroup>
        ))}
      </Dropdown>
      <button type="button" className={`${btnClass} is-icon`} title="Add the assignment and type its CC number yourself" onClick={() => add(false)}>
        <PlusIcon />
        Add
      </button>
      <button
        type="button"
        className={`${btnClass} is-accent is-icon`}
        title="Add the assignment, then move a control on your controller to set its CC"
        onClick={() => add(true)}
      >
        <LearnIcon />
        Add &amp; Learn
      </button>
    </div>
  );
}

interface TargetOption {
  group: string;
  label: string;
  target: MidiTargetRef;
}

function targetOptions(nodes: NodeInfo[], scope: MidiScope, mixerId?: number): TargetOption[] {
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

function ProgramTable() {
  const rig = useRig();
  const { state } = useMidi();
  const { presets } = usePresetList(rig.presetsVersion);
  const [shown, setShown] = useState(16);
  const assigned = Object.keys(state.programs).map(Number);
  const rows = Math.max(shown, ...assigned.map((n) => n + 1));
  const assign = (n: number, id: string) => {
    const programs = { ...state.programs };
    if (id) programs[n] = id;
    else delete programs[n];
    void midi.set({ programs });
  };
  return (
    <>
      <div className={`${midiPanelLeadClass} is-row`}>
        <span>Program Change messages load these presets. Shared by every preset.</span>
        <label className="midiPanelChannel flex items-center gap-8 text-[12px] font-semibold text-muted">
          Channel
          <Select value={state.programChannel} label="Program change channel" onChange={(programChannel) => void midi.set({ programChannel })}>
            <option value={0}>Any</option>
            {Array.from({ length: 16 }, (_, c) => (
              <option key={c} value={c + 1}>
                {c + 1}
              </option>
            ))}
          </Select>
        </label>
      </div>
      <div
        className="grid grid-cols-[repeat(2,minmax(0,1fr))] gap-y-4 gap-x-18 max-h-380 overflow-y-auto py-8 px-12 rounded-[8px] [background:var(--well)] [box-shadow:var(--recess)] [border:1px_solid_#000]"
        role="list"
      >
        {Array.from({ length: Math.min(128, rows) }, (_, n) => (
          <div
            key={n}
            className={`midiProgramsRow group/midiProgramsRow grid grid-cols-[52px_minmax(0,1fr)] items-center gap-8 ${state.programs[n] ? 'is-set' : ''}`}
            role="listitem"
          >
            <span className="font-display text-[12.5px] font-bold tracking-[0.06em] text-faint tabular-nums group-[.is-set]/midiProgramsRow:text-[#f7d27a]">
              PC {n}
            </span>
            <Dropdown className={fieldClass} aria-label={`Preset for program ${n}`} value={state.programs[n] ?? ''} onChange={(e) => assign(n, e.target.value)}>
              <option value="">— None —</option>
              <optgroup label="Factory">
                {presets
                  .filter((p) => p.factory)
                  .map((p) => (
                    <option key={p.id} value={p.id}>
                      {p.name}
                    </option>
                  ))}
              </optgroup>
              <optgroup label="User">
                {presets
                  .filter((p) => !p.factory)
                  .map((p) => (
                    <option key={p.id} value={p.id}>
                      {p.name}
                    </option>
                  ))}
              </optgroup>
              {state.programs[n] && !presets.some((p) => p.id === state.programs[n]) && <option value={state.programs[n]}>Missing: {state.programs[n]}</option>}
            </Dropdown>
          </div>
        ))}
      </div>
      {rows < 128 && (
        <button type="button" className={`${btnClass} is-small self-center`} onClick={() => setShown(Math.min(128, rows + 16))}>
          Show more programs
        </button>
      )}
    </>
  );
}

// A number box that commits on Enter or when it loses focus, so typing
// "64" is one edit (and one undo step), not two.
function NumberField({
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

function Select({ value, label, onChange, children }: { value: number; label: string; onChange: (v: number) => void; children: ReactNode }) {
  return (
    <Dropdown className={fieldClass} aria-label={label} value={value} onChange={(e) => onChange(Number(e.target.value))}>
      {children}
    </Dropdown>
  );
}
