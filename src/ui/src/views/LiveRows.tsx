// The four pads of each Live Mode: presets, stomps and the looper.
import {
  btnClass,
  fieldClass,
  formLabelClass,
  formRowClass,
  liveBankClass,
  livePadClass,
  livePadHoldClass,
  livePadNameClass,
  livePadStateClass,
  livePadSwitchClass,
  liveRowClass,
} from '../ui/classes';
import { useEffect, useState } from 'react';
import { backend } from '../bridge/backend';
import type { LiveState, LoopTrack, PresetSummary } from '../bridge/types';
import { ContextMenu, type MenuItem } from '../components/ContextMenu';
import { Led } from '../components/Controls';
import { Confirm, Modal } from '../components/Modal';
import { live, switchRoles } from '../state/live';
import { useMeter } from '../state/meters';
import { padNumber } from '../state/presets';
import { PlusIcon } from '../components/icons';
import { Dropdown } from '../components/Dropdown';

export const CATEGORY_COLORS: Record<string, string> = {
  stomp: '#e0a63a',
  amp: '#d4644f',
  cab: '#9a7b5a',
  rack: '#5d8fdb',
  capture: '#a97fd6',
  utility: '#7d8590',
};

export function tapSwitch(s: LiveState, i: number) {
  switch (s.mode) {
    case 'preset':
      return void live.slot(i);
    case 'stomp':
      return void live.stomp(i);
    case 'tuner':
      return void live.mode(s.baseMode);
    case 'tap':
      return void live.tap();
    case 'looper':
      if (i < 2) return void live.looper('track', i);
      return void (i === 2 ? live.looper('playStop') : live.looper('undo', 0));
  }
}

function useDown(): boolean[] {
  return useMeter((m) => m.live?.down) ?? [false, false, false, false];
}

export function PresetRow({ state }: { state: LiveState }) {
  const down = useDown();
  const roles = switchRoles('preset', state.gestures);
  const active = state.mode === 'preset';
  const [menu, setMenu] = useState<{ x: number; y: number; program: number } | null>(null);
  const [choose, setChoose] = useState<number | null>(null);
  const [confirmFill, setConfirmFill] = useState(false);
  const fill = () => (state.setList > 0 ? setConfirmFill(true) : void live.fill());

  return (
    <div className={`${liveRowClass} is-presets ${active ? 'is-active' : ''}`}>
      <button type="button" className={liveBankClass} aria-label="Previous bank" title="Previous bank of four presets" onClick={() => void live.bank(-1)}>
        <svg viewBox="0 0 10 16" width="10" height="16" aria-hidden="true">
          <path d="M8 2 2 8l6 6" fill="none" stroke="currentColor" strokeWidth="2" strokeLinecap="round" strokeLinejoin="round" />
        </svg>
      </button>
      {state.setList === 0 ? (
        <div className="[grid-column:2_/_6] flex flex-col justify-center gap-10 py-18 px-26 rounded-[12px] bg-[rgba(0,0,0,0.28)] [box-shadow:inset_0_1px_4px_rgba(0,0,0,0.8),0_1px_0_rgba(255,255,255,0.05)] [&_h2]:m-0 [&_h2]:font-display [&_h2]:text-[24px] [&_h2]:tracking-[0.04em] [&_p]:m-0 [&_p]:max-w-640 [&_p]:text-muted [&_p]:text-[13px] [&_p]:leading-[1.5]">
          <h2>Your set list is empty</h2>
          <p>
            Each bank is four presets in a row of the Program Change table, so the same presets answer program changes too. Start with every preset in order,
            then right-click a pad to change it.
          </p>
          <div className="flex gap-8">
            <button
              type="button"
              className={`${btnClass} is-accent`}
              data-use-all
              title="Fill the banks with every preset in your library, in order"
              onClick={() => void live.fill()}
            >
              Use All Presets
            </button>
            <button
              type="button"
              className={`${btnClass} is-icon`}
              title="Put the preset that's loaded now in the first slot"
              onClick={() => void live.assign(0, 'current').then((r) => !r.ok && alertError(r.error))}
            >
              <PlusIcon />
              Add the Current Preset
            </button>
          </div>
        </div>
      ) : (
        state.slots.map((s, i) => (
          <button
            key={s.program}
            type="button"
            className={`${livePadClass} is-preset ${s.current ? 'is-current' : ''} ${s.id ? '' : 'is-empty'} ${down[i] && active ? 'is-down' : ''}`}
            onClick={() => void live.slot(i)}
            onContextMenu={(e) => {
              e.preventDefault();
              setMenu({ x: e.clientX, y: e.clientY, program: s.program });
            }}
            aria-label={s.id ? `Preset ${s.name}` : `Empty slot ${i + 1}`}
          >
            <span className="flex items-center gap-9">
              <span className={livePadSwitchClass}>{i + 1}</span>
              <span className="flex-1 font-display text-[13px] font-bold tracking-[0.16em] uppercase text-faint group-[.is-preset.is-current]/livePad:text-[#b88a40]">
                {padNumber(s.program)}
              </span>
              <Led on={s.current} color="amber" size={10} />
            </span>
            <span data-pad-name className={livePadNameClass}>
              {s.id ? s.name : 'Empty'}
            </span>
            {active && roles[i]![1] && <span className={livePadHoldClass}>Hold: {roles[i]![1]}</span>}
          </button>
        ))
      )}
      <button type="button" className={liveBankClass} aria-label="Next bank" title="Next bank of four presets" onClick={() => void live.bank(1)}>
        <svg viewBox="0 0 10 16" width="10" height="16" aria-hidden="true">
          <path d="M2 2l6 6-6 6" fill="none" stroke="currentColor" strokeWidth="2" strokeLinecap="round" strokeLinejoin="round" />
        </svg>
      </button>
      {menu && (
        <ContextMenu
          x={menu.x}
          y={menu.y}
          onClose={() => setMenu(null)}
          items={
            [
              { label: 'Put the Current Preset Here', action: () => void live.assign(menu.program, 'current').then((r) => !r.ok && alertError(r.error)) },
              { label: 'Choose a Preset…', action: () => setChoose(menu.program) },
              { label: 'Clear This Pad', action: () => void live.assign(menu.program, '') },
              { label: 'Fill the Set List with All Presets…', action: fill },
            ] satisfies MenuItem[]
          }
        />
      )}
      {choose !== null && <ChoosePreset program={choose} onClose={() => setChoose(null)} />}
      {confirmFill && (
        <Confirm
          title="Replace the set list?"
          message="Every preset goes in, in library order. This also replaces the Program Change table."
          confirmLabel="Replace"
          danger
          onConfirm={() => void live.fill()}
          onClose={() => setConfirmFill(false)}
        />
      )}
    </div>
  );
}

let alertError: (message?: string) => void = () => {};

export function StompRow({ state }: { state: LiveState }) {
  const down = useDown();
  const roles = switchRoles('stomp', state.gestures);
  const active = state.mode === 'stomp';
  return (
    <div className={`${liveRowClass} is-stomps ${active ? 'is-active' : ''}`}>
      <span className="block" />
      {Array.from({ length: 4 }, (_, i) => {
        const s = state.stomps[i];
        return (
          <button
            key={i}
            type="button"
            className={`${livePadClass} is-stomp ${s?.on ? 'is-on' : ''} ${s ? '' : 'is-empty'} ${down[i] && active ? 'is-down' : ''}`}
            disabled={!s}
            onClick={() => void live.stomp(i)}
            aria-pressed={s ? s.on : undefined}
            aria-label={s ? `${s.name}, ${s.on ? 'on' : 'off'}` : `No stomp ${i + 1}`}
          >
            <span className="flex items-center gap-9">
              <span className={livePadSwitchClass}>{i + 1}</span>
              <span className={livePadStateClass}>{s ? (s.on ? 'On' : 'Off') : ''}</span>
              <Led on={!!s?.on} color="green" size={10} />
            </span>
            <span className={livePadNameClass}>{s ? s.name : 'No stomp'}</span>
            {active && roles[i]![1] && <span className={livePadHoldClass}>Hold: {roles[i]![1]}</span>}
          </button>
        );
      })}
      <span className="block" />
    </div>
  );
}

const LOOP_LABELS: Record<LoopTrack['state'], string> = {
  empty: 'Empty',
  countIn: 'Count-in',
  recording: 'Recording',
  playing: 'Playing',
  overdubbing: 'Overdub',
  stopped: 'Stopped',
};

export function LooperRow({ state }: { state: LiveState }) {
  const down = useDown();
  const looper = useMeter((m) => m.looper);
  const roles = switchRoles('looper', state.gestures);
  const tracks = looper?.tracks;
  const running = tracks?.some((t) => t.state === 'playing' || t.state === 'recording' || t.state === 'overdubbing') ?? false;
  const pads: { label: string; state: string; tone: string; run: () => void }[] = [0, 1].map((k) => {
    const t = tracks?.[k];
    const s = t?.state ?? 'empty';
    return {
      label: `Track ${k + 1}`,
      state: LOOP_LABELS[s],
      tone: s === 'recording' || s === 'countIn' ? 'red' : s === 'overdubbing' ? 'amber' : s === 'playing' ? 'green' : 'off',
      run: () => void live.looper('track', k),
    };
  });
  pads.push({ label: 'Play / Stop', state: running ? 'Running' : 'Stopped', tone: running ? 'green' : 'off', run: () => void live.looper('playStop') });
  pads.push({ label: 'Undo', state: 'Last track', tone: 'off', run: () => void live.looper('undo', 0) });
  return (
    <div className={`${liveRowClass} is-looper is-active`}>
      <span className="block" />
      {pads.map((p, i) => (
        <button key={p.label} type="button" className={`${livePadClass} is-loop is-${p.tone} ${down[i] ? 'is-down' : ''}`} onClick={p.run}>
          <span className="flex items-center gap-9">
            <span className={livePadSwitchClass}>{i + 1}</span>
            <span className={livePadStateClass}>{p.state}</span>
            <Led on={p.tone !== 'off'} color={p.tone === 'off' ? 'green' : p.tone} size={10} />
          </span>
          <span className={livePadNameClass}>{p.label}</span>
          {roles[i]![1] && <span className={livePadHoldClass}>Hold: {roles[i]![1]}</span>}
        </button>
      ))}
      <span className="block" />
    </div>
  );
}

function ChoosePreset({ program, onClose }: { program: number; onClose: () => void }) {
  const [list, setList] = useState<PresetSummary[]>([]);
  const [pick, setPick] = useState('');
  useEffect(() => {
    void backend.invoke('listPresets').then((r) => {
      if (!r.ok) return;
      const presets = r.presets as PresetSummary[];
      setList(presets);
      setPick(presets[0]?.id ?? '');
    });
  }, []);
  return (
    <Modal
      title={`Pad ${padNumber(program)}`}
      onClose={onClose}
      footer={
        <>
          <button type="button" className={btnClass} onClick={onClose}>
            Cancel
          </button>
          <button
            type="button"
            className={`${btnClass} is-accent`}
            disabled={!pick}
            onClick={() => {
              void live.assign(program, pick);
              onClose();
            }}
          >
            Put It Here
          </button>
        </>
      }
    >
      <label className={formRowClass}>
        <span className={formLabelClass}>Preset</span>
        <Dropdown className={fieldClass} value={pick} onChange={(e) => setPick(e.target.value)}>
          {list.map((p) => (
            <option key={p.id} value={p.id}>
              {p.name}
              {p.factory ? ' (factory)' : ''}
            </option>
          ))}
        </Dropdown>
      </label>
    </Modal>
  );
}

// Errors from set-list edits show as a dialog.
export function LiveErrors() {
  const [message, setMessage] = useState('');
  alertError = (m) => m && setMessage(m);
  if (!message) return null;
  return (
    <Modal
      title="Can't do that"
      onClose={() => setMessage('')}
      footer={
        <button type="button" className={`${btnClass} is-accent`} onClick={() => setMessage('')}>
          OK
        </button>
      }
    >
      <p>{message}</p>
    </Modal>
  );
}
