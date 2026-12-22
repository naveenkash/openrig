// Live Mode (F23; the reference app manual §4.1.3): the whole window becomes a
// stage view for a footswitch controller. Top row: the bank of four
// presets. Bottom row: the first four stomps (or the looper's buttons in
// Looper mode). A green bar marks the row the switches drive. The current
// preset's name is big enough to read from the floor.
//
// The switches are handled in C++ (engine/Live.h). Here the pads can be
// clicked, the keys 1-4 tap them, and ← → change bank.
import {
  btnClass,
  fieldClass,
  formLabelClass,
  formRowClass,
  liveBankClass,
  liveClass,
  liveIconClass,
  livePadClass,
  livePadHoldClass,
  livePadNameClass,
  livePadStateClass,
  livePadSwitchClass,
  liveRowClass,
  liveTakeoverClass,
  liveTakeoverHintClass,
} from '../ui/classes';
import { useEffect, useRef, useState, type CSSProperties } from 'react';
import { backend } from '../bridge/backend';
import type { LiveModeName, LiveProfile, LiveState, LoopTrack, PresetSummary } from '../bridge/types';
import { ContextMenu, type MenuItem } from '../components/ContextMenu';
import { Led } from '../components/Controls';
import { Confirm, Modal } from '../components/Modal';
import { comboHint, live, switchRoles, useLive } from '../state/live';
import { useMeters } from '../state/meters';
import { midi, useMidi } from '../state/midi';
import { setMode as setAppMode } from '../state/mode';
import { TunerDisplay } from './TunerView';
import { ControllerIcon, LearnIcon, PlusIcon } from '../components/icons';
import { Dropdown } from '../components/Dropdown';

const LIVE_TIPS: Record<string, string> = {
  preset: 'Presets: the four switches load the presets in this bank',
  stomp: 'Stomps: the four switches turn pedals on and off',
  tuner: 'Tuner: a full-screen tuner',
  tap: 'Tap Tempo: tap any switch in time to set the BPM',
  looper: 'Looper: the switches run the looper',
};
const MODES: [LiveModeName, string][] = [
  ['preset', 'Presets'],
  ['stomp', 'Stomps'],
  ['tuner', 'Tuner'],
  ['tap', 'Tap Tempo'],
  ['looper', 'Looper'],
];

const CATEGORY_COLORS: Record<string, string> = {
  stomp: '#e0a63a',
  amp: '#d4644f',
  cab: '#9a7b5a',
  rack: '#5d8fdb',
  capture: '#a97fd6',
  utility: '#7d8590',
};

export function LiveView() {
  const state = useLive();
  const [error, setError] = useState('');
  const [setup, setSetup] = useState(false);
  const [fullScreen, setFullScreen] = useState(false);
  useEffect(() => {
    void live.open().then(setError);
    return () => {
      live.close();
      void backend.invoke('setFullScreen', { on: false });
    };
  }, []);

  // The looper's settings are applied when it's first used here.
  const mode = state?.mode;
  useEffect(() => {
    if (mode === 'looper') void backend.invoke('looperEnable');
  }, [mode]);

  // Keys: 1-4 are the switches, arrows change bank.
  const latest = useRef(state);
  latest.current = state;
  useEffect(() => {
    const onKey = (e: KeyboardEvent) => {
      const s = latest.current;
      if (!s || e.metaKey || e.ctrlKey || e.altKey || document.querySelector('.modal-backdrop')) return;
      const t = e.target as HTMLElement;
      if (t.tagName === 'INPUT' || t.tagName === 'SELECT' || t.tagName === 'TEXTAREA') return;
      if (e.key >= '1' && e.key <= '4') tapSwitch(s, Number(e.key) - 1);
      else if (e.key === 'ArrowLeft') void live.bank(-1);
      else if (e.key === 'ArrowRight') void live.bank(1);
      else return;
      e.preventDefault();
    };
    window.addEventListener('keydown', onKey);
    return () => window.removeEventListener('keydown', onKey);
  }, []);

  if (!state) return <section className={`${liveClass} is-loading`}>{error || 'Starting Live Mode…'}</section>;

  const toggleFullScreen = () => {
    const on = !fullScreen;
    void backend.invoke('setFullScreen', { on }).then((r) => r.ok && setFullScreen(on));
  };

  return (
    <section className={`${liveClass} is-${state.mode}`} aria-label="Live Mode">
      <header className="flex-none flex items-center gap-18 px-22 pt-16 pb-10 [@media_(max-height:_700px)]:pt-10">
        <div className="flex-none flex items-center gap-8 h-26 py-0 pr-11 pl-9 rounded-[13px] font-display text-[13px] font-extrabold tracking-[0.24em] uppercase text-[#ffb3a8] bg-[rgba(255,75,59,0.12)] [box-shadow:inset_0_0_0_1px_rgba(255,75,59,0.35)]">
          <Led on color="red" size={9} />
          Live
        </div>
        <div className="flex-1 min-w-0 flex flex-col">
          <span className="font-display text-[13px] font-bold tracking-[0.2em] uppercase text-[#a3876a]">
            Bank {state.bank + 1}
            {state.slots.find((s) => s.current) ? ` · P${String((state.slots.find((s) => s.current)?.program ?? 0) + 1).padStart(3, '0')}` : ''}
          </span>
          <h1 className="truncate m-0 flex items-center gap-12 min-w-0 font-display text-[length:clamp(30px,4.4vw,54px)] font-bold leading-[1.02] tracking-[0.02em] text-[#f6efe2] [text-shadow:0_2px_18px_rgba(255,190,110,0.18),0_1px_0_rgba(0,0,0,0.8)]">
            {state.presetName || 'Unsaved Rig'}
            {state.modified && (
              <span className="size-9 flex-none rounded-[50%] bg-[#ffc44d] [box-shadow:0_0_8px_rgba(255,196,77,0.9)]" title="Edited since it was loaded" />
            )}
          </h1>
        </div>
        <nav
          className="flex-none flex gap-2 p-3 rounded-[9px] bg-[#07080a] [box-shadow:inset_0_1px_3px_rgba(0,0,0,0.9),0_1px_0_rgba(255,255,255,0.06)]"
          aria-label="Footswitch mode"
        >
          {MODES.map(([m, label]) => (
            <button
              key={m}
              type="button"
              className={`h-30 py-0 px-13 border-0 rounded-[6px] cursor-pointer bg-transparent text-muted font-display text-[13px] font-bold tracking-[0.12em] uppercase hover:text-ink [&.is-on]:text-[#0f2a19] [&.is-on]:[background:linear-gradient(#7dffaf,#2fbf6a)] [&.is-on]:[box-shadow:inset_0_1px_0_rgba(255,255,255,0.5),0_0_12px_rgba(77,255,142,0.35)] ${state.mode === m ? 'is-on' : ''}`}
              aria-pressed={state.mode === m}
              title={LIVE_TIPS[m]}
              onClick={() => void live.mode(m)}
            >
              {label}
            </button>
          ))}
        </nav>
        <div className="flex-none flex items-center gap-6">
          <button
            type="button"
            className={`${btnClass} is-small is-icon`}
            title="Set up your foot controller: learn its switches and calibrate the pedal"
            onClick={() => setSetup(true)}
          >
            <ControllerIcon />
            Controller…
          </button>
          <button
            type="button"
            className={liveIconClass}
            aria-label={fullScreen ? 'Leave full screen' : 'Full screen'}
            title={fullScreen ? 'Leave full screen' : 'Full screen'}
            onClick={toggleFullScreen}
          >
            <svg viewBox="0 0 16 16" width="15" height="15" aria-hidden="true" fill="none" stroke="currentColor" strokeWidth="1.6" strokeLinecap="round">
              {fullScreen ? <path d="M6 2v4H2M10 2v4h4M6 14v-4H2M10 14v-4h4" /> : <path d="M2 6V2h4M14 6V2h-4M2 10v4h4M14 10v4h-4" />}
            </svg>
          </button>
          <button type="button" className={liveIconClass} aria-label="Leave Live Mode" title="Leave Live Mode" onClick={() => setAppMode('rig')}>
            <svg viewBox="0 0 16 16" width="14" height="14" aria-hidden="true" fill="none" stroke="currentColor" strokeWidth="1.8" strokeLinecap="round">
              <path d="M3.5 3.5l9 9M12.5 3.5l-9 9" />
            </svg>
          </button>
        </div>
      </header>

      <div className="flex-1 min-h-0 grid grid-cols-[minmax(0,1fr)_74px] grid-rows-[minmax(0,1.15fr)_minmax(0,1fr)] gap-y-14 gap-x-18 px-22 pt-8 pb-14">
        {state.mode === 'tuner' ? (
          <LiveTuner />
        ) : state.mode === 'tap' ? (
          <LiveTap tempo={state.tempo} />
        ) : (
          <>
            <PresetRow state={state} />
            {state.mode === 'looper' ? <LooperRow state={state} /> : <StompRow state={state} />}
          </>
        )}
        <ExpressionGauge state={state} />
      </div>

      <footer className="flex-none flex items-center gap-18 px-22 pt-9 pb-12 [border-top:1px_solid_rgba(255,255,255,0.04)]">
        <div className="flex-1 min-w-0 flex gap-6 overflow-hidden [mask-image:linear-gradient(90deg,#000_92%,transparent)]" aria-label="The chain">
          {state.chain.map((b) => (
            <span
              key={b.node}
              className={`flex-none flex items-center gap-6 h-22 py-0 pr-9 pl-7 rounded-[11px] whitespace-nowrap text-[11px] font-semibold text-[#6a6e77] bg-[rgba(255,255,255,0.03)] [box-shadow:inset_0_0_0_1px_rgba(255,255,255,0.05)] [&_i]:size-7 [&_i]:rounded-[50%] [&_i]:[background:#2b2f35] [&.is-on]:text-[#cfcabe] [&.is-on]:[&_i]:[background:var(--chip)] [&.is-on]:[&_i]:[box-shadow:0_0_6px_var(--chip)] ${b.on ? 'is-on' : ''}`}
              style={{ '--chip': CATEGORY_COLORS[b.category] ?? '#888' } as CSSProperties}
            >
              <i />
              {b.name}
            </span>
          ))}
        </div>
        <div className="flex-none flex items-center gap-14 text-[11.5px] font-semibold tracking-[0.06em] text-[#8d7a63]">
          {state.gestures ? comboHint(state.mode) : 'Hold gestures are off: choose the mode here'}
          <span className="text-faint">Keys 1–4 · ← → bank</span>
        </div>
      </footer>
      {setup && <LiveSetup state={state} onClose={() => setSetup(false)} />}
      <LiveErrors />
    </section>
  );
}

function tapSwitch(s: LiveState, i: number) {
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

// ------------------------------------------------------------- rows

function useDown(): boolean[] {
  return useMeters().live?.down ?? [false, false, false, false];
}

function PresetRow({ state }: { state: LiveState }) {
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
                P{String(s.program + 1).padStart(3, '0')}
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

function StompRow({ state }: { state: LiveState }) {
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

function LooperRow({ state }: { state: LiveState }) {
  const down = useDown();
  const looper = useMeters().looper;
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

function LiveTuner() {
  const reading = useMeters().tuner;
  return (
    <div className={`${liveTakeoverClass} is-tuner`}>
      <TunerDisplay reading={reading} muted />
      <p className={liveTakeoverHintClass}>Output muted · tap any switch to go back</p>
    </div>
  );
}

function LiveTap({ tempo }: { tempo: number }) {
  const period = 60 / Math.max(30, tempo);
  return (
    <button type="button" className={`${liveTakeoverClass} is-tap`} onClick={() => void live.tap()}>
      <span
        className="size-260 absolute rounded-[50%] [border:2px_solid_rgba(255,196,77,0.5)] [animation:live-pulse_0.5s_ease-out_infinite] motion-reduce:[animation:none]"
        style={{ animationDuration: `${period}s` }}
        aria-hidden="true"
      />
      <span className="relative font-display text-[length:clamp(80px,12vw,150px)] font-bold leading-[0.9] text-[#ffc44d] [text-shadow:0_0_30px_rgba(255,196,77,0.35)] tabular-nums">
        {tempo.toFixed(1)}
      </span>
      <span className="relative font-display text-[20px] font-extrabold tracking-[0.3em] text-[#a3876a]">BPM</span>
      <span className={liveTakeoverHintClass}>Tap any switch in time (or click here) · hold a switch to go back</span>
    </button>
  );
}

function ExpressionGauge({ state }: { state: LiveState }) {
  const raw = useMeters().live?.expression ?? -1;
  const value = state.expression?.value ?? 0;
  return (
    <aside
      className={`group/liveExp [grid-column:2] [grid-row:1_/_3] flex flex-col items-center gap-8 min-h-0 pt-12 ${state.expression ? '' : 'is-idle'}`}
      aria-label="Expression pedal"
    >
      <span className="font-display text-[10.5px] font-extrabold tracking-[0.18em] uppercase text-faint [writing-mode:horizontal-tb]">Expression</span>
      <div className="relative flex-1 w-26 rounded-[13px] overflow-hidden bg-[#050506] [box-shadow:inset_0_2px_6px_#000,0_1px_0_rgba(255,255,255,0.07)]">
        <span
          className="absolute left-3 right-3 bottom-3 rounded-[10px] [background:linear-gradient(0deg,#1f8f48,#7dffaf)] [box-shadow:0_0_12px_rgba(77,255,142,0.45)] [transition:height_0.05s_linear] max-h-[calc(100%_-_6px)] group-[.is-idle]/liveExp:hidden"
          style={{ height: `${value * 100}%` }}
        />
        {raw >= 0 && (
          <span
            className="absolute left-0 right-0 h-2 bg-[#f6f3ea] [box-shadow:0_0_4px_rgba(255,255,255,0.8)]"
            style={{ bottom: `${(raw / 127) * 100}%` }}
            title={`CC value ${raw}`}
          />
        )}
      </div>
      <span className="max-w-74 text-center text-[10.5px] font-semibold text-muted leading-[1.25] group-[.is-idle]/liveExp:text-faint">
        {state.expression ? state.expression.name : 'No pedal in the chain'}
      </span>
    </aside>
  );
}

// ------------------------------------------------------------- dialogs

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
      title={`Pad P${String(program + 1).padStart(3, '0')}`}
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

const DEFAULT_PROFILE: LiveProfile = {
  switches: [80, 81, 82, 83].map((number) => ({ kind: 'cc', number })),
  channel: 0,
  momentary: true,
  holds: true,
  holdMs: 600,
  expressionCc: 11,
  expressionMin: 0,
  expressionMax: 127,
  expressionTarget: 'auto',
};

// The "Live controller" profile: how the pedalboard talks.
function LiveSetup({ state, onClose }: { state: LiveState; onClose: () => void }) {
  const profile = useMidi().state.live ?? DEFAULT_PROFILE;
  const raw = useMeters().live?.expression ?? -1;
  const [seen, setSeen] = useState<[number, number] | null>(null);
  const set = (change: Partial<LiveProfile>) => void midi.set({ live: { ...profile, ...change } });
  const setSwitch = (i: number, change: Partial<LiveProfile['switches'][number]>) =>
    set({ switches: profile.switches.map((s, k) => (k === i ? { ...s, ...change } : s)) });
  useEffect(() => {
    if (state.calibrating && raw >= 0) setSeen((s) => (s ? [Math.min(s[0], raw), Math.max(s[1], raw)] : [raw, raw]));
  }, [raw, state.calibrating]);
  const close = () => {
    if (state.learning >= 0) void live.learn(-1);
    if (state.calibrating) void live.calibrate(false, false);
    onClose();
  };
  const learnButton = (what: number) =>
    state.learning === what ? (
      <button
        type="button"
        className={`${btnClass} is-small is-learning`}
        title="Waiting for the controller. Click to cancel"
        onClick={() => void live.learn(-1)}
      >
        {what === 4 ? 'Move the pedal…' : 'Press the switch…'}
      </button>
    ) : (
      <button
        type="button"
        className={`${btnClass} is-small is-icon`}
        title={what === 4 ? 'Learn: then move the pedal on your controller' : 'Learn: then press the switch on your controller'}
        onClick={() => void live.learn(what)}
      >
        <LearnIcon />
        Learn
      </button>
    );
  const number = (value: number, onChange: (n: number) => void, label: string, min = 0, max = 127) => (
    <input
      className={`${fieldClass} w-64!`}
      type="number"
      aria-label={label}
      min={min}
      max={max}
      value={value}
      onChange={(e) => {
        const n = Number(e.target.value);
        if (Number.isFinite(n)) onChange(Math.min(max, Math.max(min, Math.round(n))));
      }}
    />
  );

  return (
    <Modal
      title="Live Controller"
      onClose={close}
      width={620}
      footer={
        <button type="button" className={`${btnClass} is-accent`} onClick={close}>
          Done
        </button>
      }
    >
      <div className="flex flex-col gap-14">
        <p className="m-0 text-[12px] leading-[1.5] text-muted">Any MIDI pedalboard works. Press Learn, then the switch or pedal on your controller.</p>
        <div className="grid grid-cols-[1fr_1fr] gap-y-8 gap-x-16">
          {profile.switches.map((s, i) => (
            <div key={i} className="liveSetupSwitch flex items-center gap-8">
              <span className={livePadSwitchClass}>{i + 1}</span>
              <Dropdown
                className={fieldClass}
                aria-label={`Switch ${i + 1} sends`}
                value={s.kind}
                onChange={(e) => setSwitch(i, { kind: e.target.value as 'cc' | 'program' })}
              >
                <option value="cc">CC</option>
                <option value="program">Program</option>
              </Dropdown>
              {number(s.number, (n) => setSwitch(i, { number: n }), `Switch ${i + 1} number`)}
              {learnButton(i)}
            </div>
          ))}
        </div>
        <div className="liveSetupOptions flex flex-col gap-9">
          <label className={formRowClass}>
            <span className={formLabelClass}>Channel</span>
            <Dropdown className={fieldClass} value={profile.channel} onChange={(e) => set({ channel: Number(e.target.value) })}>
              <option value={0}>Any</option>
              {Array.from({ length: 16 }, (_, k) => (
                <option key={k + 1} value={k + 1}>
                  {k + 1}
                </option>
              ))}
            </Dropdown>
          </label>
          <label className="flex items-center gap-8 text-[12.5px]">
            <input type="checkbox" checked={profile.momentary} onChange={(e) => set({ momentary: e.target.checked })} />
            Momentary switches (they send a release)
          </label>
          <label className="flex items-center gap-8 text-[12.5px]">
            <input type="checkbox" checked={profile.holds} disabled={!profile.momentary} onChange={(e) => set({ holds: e.target.checked })} />
            Hold gestures, after
            {number(profile.holdMs, (n) => set({ holdMs: n }), 'Hold time in milliseconds', 250, 2000)}
            ms
          </label>
          <p className="m-0 text-[12px] leading-[1.5] text-muted">
            With hold gestures on, a tap acts when the switch is released. Program-change switches and latching switches act at once, and the mode is chosen on
            screen.
          </p>
        </div>
        <h3 className="mx-0 mt-4 mb-0 font-display text-[14px] tracking-[0.14em] uppercase text-muted">Expression pedal</h3>
        <div className="liveSetupExp grid grid-cols-[auto_auto_1fr] items-center gap-10">
          <label className={formRowClass}>
            <span className={formLabelClass}>CC</span>
            {number(profile.expressionCc, (n) => set({ expressionCc: n }), 'Expression CC', -1)}
          </label>
          {learnButton(4)}
          <label className={formRowClass}>
            <span className={formLabelClass}>Drives</span>
            <Dropdown
              className={fieldClass}
              value={profile.expressionTarget}
              onChange={(e) => set({ expressionTarget: e.target.value as LiveProfile['expressionTarget'] })}
            >
              <option value="auto">The first wah or volume pedal</option>
              <option value="wah">The first wah</option>
              <option value="volume">The first volume pedal</option>
              <option value="off">Nothing (use your own MIDI bindings)</option>
            </Dropdown>
          </label>
        </div>
        <div className="flex items-center gap-10">
          <div className="relative flex-1 h-12 rounded-[6px] bg-[#050506] [box-shadow:inset_0_1px_3px_#000]" aria-hidden="true">
            <span
              className="absolute top-3 bottom-3 rounded-[3px] bg-[rgba(77,255,142,0.35)]"
              style={{ left: `${(profile.expressionMin / 127) * 100}%`, right: `${100 - (profile.expressionMax / 127) * 100}%` }}
            />
            {state.calibrating && seen && (
              <span
                className="absolute top-3 bottom-3 rounded-[3px] bg-[rgba(255,196,77,0.6)]"
                style={{ left: `${(seen[0] / 127) * 100}%`, right: `${100 - (seen[1] / 127) * 100}%` }}
              />
            )}
            {raw >= 0 && <span className="absolute -top-2 -bottom-2 w-2 -ml-1 bg-[#f6f3ea]" style={{ left: `${(raw / 127) * 100}%` }} />}
          </div>
          <span className="text-[11.5px] font-semibold text-muted tabular-nums whitespace-nowrap">
            {profile.expressionMin}–{profile.expressionMax}
            {raw >= 0 ? ` · now ${raw}` : ''}
          </span>
          {state.calibrating ? (
            <>
              <button type="button" className={`${btnClass} is-small is-accent`} onClick={() => void live.calibrate(false, true).then(() => setSeen(null))}>
                Keep
              </button>
              <button type="button" className={`${btnClass} is-small`} onClick={() => void live.calibrate(false, false).then(() => setSeen(null))}>
                Cancel
              </button>
            </>
          ) : (
            <button type="button" className={`${btnClass} is-small`} onClick={() => void live.calibrate(true)} title="Rock the pedal heel to toe, then Keep">
              Calibrate
            </button>
          )}
        </div>
      </div>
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
