// The MIDI control panel (F24), opened from the Bottom Bar's MIDI button.
// Like the reference app's MIDI window: a list of controller assignments for this
// preset and for all presets, each with its CC, channel, range, curve and
// mode, plus the program-change table that picks presets by number.
import { btnClass, fieldClass, iconBtnClass, midiPanelLeadClass, midiTableRowClass, segBtnClass, segClass } from '../ui/classes';
import { useState } from 'react';
import type { MidiBinding } from '../bridge/types';
import { Modal } from '../components/Modal';
import { defaultBinding, describeTarget, midi, sameTarget, useMidi, type MidiScope, type MidiTargetRef } from '../state/midi';
import { useRig } from '../state/rig';
import { usePresetList } from '../state/usePresetList';
import { LearnIcon, PlusIcon, TrashIcon } from '../components/icons';
import { Dropdown } from '../components/Dropdown';
import { AutomationPanes } from './AutomationPanes';
import { CURVES, NumberField, Select, isSwitch, nearestCurve, targetOptions } from './MidiFields';

export type MidiTab = MidiScope | 'programs' | 'automation';

export function MidiPanel({ onClose, initialTab = 'preset' }: { onClose: () => void; initialTab?: MidiTab }) {
  const [tab, setTab] = useState<MidiTab>(initialTab);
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
            ] as [MidiTab, string][]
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
