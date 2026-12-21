// The MIDI control panel (F24), opened from the Bottom Bar's MIDI button.
// Like the reference app's MIDI window: a list of controller assignments for this
// preset and for all presets, each with its CC, channel, range, curve and
// mode, plus the program-change table that picks presets by number.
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
import { ChevronIcon, LearnIcon, PlusIcon, TrashIcon } from './icons';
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
          <span className="midi-panel__hint">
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
          <button type="button" className="btn btn--accent" onClick={onClose}>
            Done
          </button>
        </>
      }
    >
      <div className="midi-panel">
        <div className="seg seg--inline midi-panel__tabs" role="tablist">
          {(
            [
              ['preset', `This Preset (${state.preset.length})`],
              ['global', `All Presets (${state.global.length})`],
              ['programs', 'Program Change'],
              ...(state.hosted ? [['automation', `Automation (${state.automation?.length ?? 0})`]] : []),
            ] as [Tab, string][]
          ).map(([id, label]) => (
            <button key={id} type="button" role="tab" aria-selected={tab === id} className={`seg__btn${tab === id ? ' is-on' : ''}`} onClick={() => setTab(id)}>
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
      <p className="midi-panel__lead">
        {scope === 'preset'
          ? 'Assignments saved with this preset. They follow the gear they control.'
          : 'Assignments that work in every preset: footswitches for stomp slots, preset changes, levels and the tuner.'}
      </p>
      <div className="midi-table" role="table" aria-label={scope === 'preset' ? 'Preset assignments' : 'Global assignments'}>
        <div className="midi-table__row midi-table__row--head" role="row">
          {['Control', 'CC', 'Channel', 'Min', 'Max', 'Curve', 'Mode', ''].map((h, i) => (
            <span key={i} role="columnheader">
              {h}
            </span>
          ))}
        </div>
        {list.length === 0 && <div className="midi-table__empty">No assignments yet. Add one below, or use MIDI Learn on a control.</div>}
        {list.map((b, i) => {
          const learningThis = !!learningTarget && sameTarget(learningTarget, b);
          return (
            <div key={i} className={`midi-table__row${learningThis ? ' is-learning' : ''}`} role="row">
              <span className="midi-table__target" title={describeTarget(b, rig.rig)}>
                {describeTarget(b, rig.rig)}
              </span>
              <span className="midi-table__cc">
                <NumberField value={b.cc} min={0} max={127} label="CC number" onCommit={(cc) => replace(i, { cc })} />
                <button
                  type="button"
                  className={`btn btn--small btn--icon midi-table__learn${learningThis ? ' btn--on' : ''}`}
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
                className="icon-btn midi-table__remove"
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
      <p className="midi-panel__lead">
        Your DAW sees sixteen parameters, Param 1 to Param 16. Choose a control on the left and a parameter on the right, then Add: the parameter’s automation
        lane then moves that control. Assignments are saved with the project and with the preset.
      </p>
      <div className="auto-panes">
        <div className="auto-pane">
          <div className="auto-pane__head">Rig controls</div>
          <div className="auto-pane__list" role="listbox" aria-label="Rig controls">
            {groups.map((g) => (
              <div key={g} className="auto-group">
                <button type="button" className="auto-group__title" aria-expanded={!closed.has(g)} onClick={() => toggle(g)}>
                  <span className={`selector__caret${closed.has(g) ? '' : ' is-open'}`} aria-hidden="true" />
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
                          className={`auto-item${on ? ' is-on' : ''}`}
                          onClick={() => setPicked(o.target)}
                          onDoubleClick={() => {
                            setPicked(o.target);
                            automation.assign(slot, o.target);
                          }}
                        >
                          <span>{o.label}</span>
                          {at !== null && <span className="auto-item__slot">{hostSlotName(at)}</span>}
                        </button>
                      );
                    })}
              </div>
            ))}
          </div>
        </div>
        <div className="auto-mid">
          <button
            type="button"
            className="btn btn--accent btn--icon"
            disabled={!picked}
            title={picked ? `Assign the chosen control to ${hostSlotName(slot)}` : 'Choose a control on the left first'}
            onClick={add}
          >
            <PlusIcon />
            Add
          </button>
          <button
            type="button"
            className="btn btn--icon"
            disabled={!bySlot.has(slot)}
            title={`Free ${hostSlotName(slot)}`}
            onClick={() => automation.clear(slot)}
          >
            <TrashIcon />
            Remove
          </button>
          <button type="button" className="btn" disabled={list.length === 0} title="Free all sixteen parameters" onClick={() => automation.clearAll()}>
            Remove All
          </button>
          <div className="auto-mid__move">
            <button
              type="button"
              className="icon-btn"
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
              className="icon-btn"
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
        <div className="auto-pane">
          <div className="auto-pane__head">DAW automation</div>
          <div className="auto-pane__list" role="listbox" aria-label="DAW automation parameters">
            {Array.from({ length: HOST_SLOTS }, (_, s) => {
              const b = bySlot.get(s);
              return (
                <button
                  key={s}
                  type="button"
                  role="option"
                  aria-selected={slot === s}
                  className={`auto-item auto-item--slot${slot === s ? ' is-on' : ''}${b ? ' is-set' : ''}`}
                  onClick={() => setSlot(s)}
                >
                  <span className="auto-item__num">{hostSlotName(s)}</span>
                  <span className="auto-item__what">{b ? describeHostBinding(b, rig.rig) : '—'}</span>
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
    <div className="midi-add">
      <span className="midi-add__label">Add</span>
      <Dropdown className="field midi-add__select" aria-label="Control to assign" value={choice} onChange={(e) => setChoice(Number(e.target.value))}>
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
      <button type="button" className="btn btn--icon" title="Add the assignment and type its CC number yourself" onClick={() => add(false)}>
        <PlusIcon />
        Add
      </button>
      <button
        type="button"
        className="btn btn--accent btn--icon"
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
      <div className="midi-panel__lead midi-panel__lead--row">
        <span>Program Change messages load these presets. Shared by every preset.</span>
        <label className="midi-panel__channel">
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
      <div className="midi-programs" role="list">
        {Array.from({ length: Math.min(128, rows) }, (_, n) => (
          <div key={n} className={`midi-programs__row${state.programs[n] ? ' is-set' : ''}`} role="listitem">
            <span className="midi-programs__num">PC {n}</span>
            <Dropdown className="field" aria-label={`Preset for program ${n}`} value={state.programs[n] ?? ''} onChange={(e) => assign(n, e.target.value)}>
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
        <button type="button" className="btn btn--small midi-programs__more" onClick={() => setShown(Math.min(128, rows + 16))}>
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
    <span className="midi-number">
      <input
        className="field"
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
      {suffix && <span className="midi-number__suffix">{suffix}</span>}
    </span>
  );
}

function Select({ value, label, onChange, children }: { value: number; label: string; onChange: (v: number) => void; children: ReactNode }) {
  return (
    <Dropdown className="field" aria-label={label} value={value} onChange={(e) => onChange(Number(e.target.value))}>
      {children}
    </Dropdown>
  );
}
