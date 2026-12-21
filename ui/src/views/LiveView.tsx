// Live Mode (F23; the reference app manual §4.1.3): the whole window becomes a
// stage view for a footswitch controller. Top row: the bank of four
// presets. Bottom row: the first four stomps (or the looper's buttons in
// Looper mode). A green bar marks the row the switches drive. The current
// preset's name is big enough to read from the floor.
//
// The switches are handled in C++ (engine/Live.h). Here the pads can be
// clicked, the keys 1-4 tap them, and ← → change bank.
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
import { ControllerIcon, LearnIcon, PlusIcon } from './icons';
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

  if (!state) return <section className="live live--loading">{error || 'Starting Live Mode…'}</section>;

  const toggleFullScreen = () => {
    const on = !fullScreen;
    void backend.invoke('setFullScreen', { on }).then((r) => r.ok && setFullScreen(on));
  };

  return (
    <section className={`live live--${state.mode}`} aria-label="Live Mode">
      <header className="live-head">
        <div className="live-badge">
          <Led on color="red" size={9} />
          Live
        </div>
        <div className="live-now">
          <span className="live-now__meta">
            Bank {state.bank + 1}
            {state.slots.find((s) => s.current) ? ` · P${String((state.slots.find((s) => s.current)?.program ?? 0) + 1).padStart(3, '0')}` : ''}
          </span>
          <h1 className="live-now__name">
            {state.presetName || 'Unsaved Rig'}
            {state.modified && <span className="live-now__dot" title="Edited since it was loaded" />}
          </h1>
        </div>
        <nav className="live-modes" aria-label="Footswitch mode">
          {MODES.map(([m, label]) => (
            <button
              key={m}
              type="button"
              className={`live-mode${state.mode === m ? ' is-on' : ''}`}
              aria-pressed={state.mode === m}
              title={LIVE_TIPS[m]}
              onClick={() => void live.mode(m)}
            >
              {label}
            </button>
          ))}
        </nav>
        <div className="live-head__tools">
          <button
            type="button"
            className="btn btn--small btn--icon"
            title="Set up your foot controller: learn its switches and calibrate the pedal"
            onClick={() => setSetup(true)}
          >
            <ControllerIcon />
            Controller…
          </button>
          <button
            type="button"
            className="live-icon"
            aria-label={fullScreen ? 'Leave full screen' : 'Full screen'}
            title={fullScreen ? 'Leave full screen' : 'Full screen'}
            onClick={toggleFullScreen}
          >
            <svg viewBox="0 0 16 16" width="15" height="15" aria-hidden="true" fill="none" stroke="currentColor" strokeWidth="1.6" strokeLinecap="round">
              {fullScreen ? <path d="M6 2v4H2M10 2v4h4M6 14v-4H2M10 14v-4h4" /> : <path d="M2 6V2h4M14 6V2h-4M2 10v4h4M14 10v4h-4" />}
            </svg>
          </button>
          <button type="button" className="live-icon" aria-label="Leave Live Mode" title="Leave Live Mode" onClick={() => setAppMode('rig')}>
            <svg viewBox="0 0 16 16" width="14" height="14" aria-hidden="true" fill="none" stroke="currentColor" strokeWidth="1.8" strokeLinecap="round">
              <path d="M3.5 3.5l9 9M12.5 3.5l-9 9" />
            </svg>
          </button>
        </div>
      </header>

      <div className="live-stage">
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

      <footer className="live-foot">
        <div className="live-chain" aria-label="The chain">
          {state.chain.map((b) => (
            <span key={b.node} className={`live-chip${b.on ? ' is-on' : ''}`} style={{ '--chip': CATEGORY_COLORS[b.category] ?? '#888' } as CSSProperties}>
              <i />
              {b.name}
            </span>
          ))}
        </div>
        <div className="live-hint">
          {state.gestures ? comboHint(state.mode) : 'Hold gestures are off: choose the mode here'}
          <span className="live-hint__keys">Keys 1–4 · ← → bank</span>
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
    <div className={`live-row live-row--presets${active ? ' is-active' : ''}`}>
      <button type="button" className="live-bank" aria-label="Previous bank" title="Previous bank of four presets" onClick={() => void live.bank(-1)}>
        <svg viewBox="0 0 10 16" width="10" height="16" aria-hidden="true">
          <path d="M8 2 2 8l6 6" fill="none" stroke="currentColor" strokeWidth="2" strokeLinecap="round" strokeLinejoin="round" />
        </svg>
      </button>
      {state.setList === 0 ? (
        <div className="live-empty">
          <h2>Your set list is empty</h2>
          <p>
            Each bank is four presets in a row of the Program Change table, so the same presets answer program changes too. Start with every preset in order,
            then right-click a pad to change it.
          </p>
          <div className="live-empty__actions">
            <button
              type="button"
              className="btn btn--accent"
              title="Fill the banks with every preset in your library, in order"
              onClick={() => void live.fill()}
            >
              Use All Presets
            </button>
            <button
              type="button"
              className="btn btn--icon"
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
            className={`live-pad live-pad--preset${s.current ? ' is-current' : ''}${s.id ? '' : ' is-empty'}${down[i] && active ? ' is-down' : ''}`}
            onClick={() => void live.slot(i)}
            onContextMenu={(e) => {
              e.preventDefault();
              setMenu({ x: e.clientX, y: e.clientY, program: s.program });
            }}
            aria-label={s.id ? `Preset ${s.name}` : `Empty slot ${i + 1}`}
          >
            <span className="live-pad__top">
              <span className="live-pad__switch">{i + 1}</span>
              <span className="live-pad__program">P{String(s.program + 1).padStart(3, '0')}</span>
              <Led on={s.current} color="amber" size={10} />
            </span>
            <span className="live-pad__name">{s.id ? s.name : 'Empty'}</span>
            {active && roles[i]![1] && <span className="live-pad__hold">Hold: {roles[i]![1]}</span>}
          </button>
        ))
      )}
      <button type="button" className="live-bank" aria-label="Next bank" title="Next bank of four presets" onClick={() => void live.bank(1)}>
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
    <div className={`live-row live-row--stomps${active ? ' is-active' : ''}`}>
      <span className="live-row__spacer" />
      {Array.from({ length: 4 }, (_, i) => {
        const s = state.stomps[i];
        return (
          <button
            key={i}
            type="button"
            className={`live-pad live-pad--stomp${s?.on ? ' is-on' : ''}${s ? '' : ' is-empty'}${down[i] && active ? ' is-down' : ''}`}
            disabled={!s}
            onClick={() => void live.stomp(i)}
            aria-pressed={s ? s.on : undefined}
            aria-label={s ? `${s.name}, ${s.on ? 'on' : 'off'}` : `No stomp ${i + 1}`}
          >
            <span className="live-pad__top">
              <span className="live-pad__switch">{i + 1}</span>
              <span className="live-pad__state">{s ? (s.on ? 'On' : 'Off') : ''}</span>
              <Led on={!!s?.on} color="green" size={10} />
            </span>
            <span className="live-pad__name">{s ? s.name : 'No stomp'}</span>
            {active && roles[i]![1] && <span className="live-pad__hold">Hold: {roles[i]![1]}</span>}
          </button>
        );
      })}
      <span className="live-row__spacer" />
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
    <div className="live-row live-row--looper is-active">
      <span className="live-row__spacer" />
      {pads.map((p, i) => (
        <button key={p.label} type="button" className={`live-pad live-pad--loop live-pad--${p.tone}${down[i] ? ' is-down' : ''}`} onClick={p.run}>
          <span className="live-pad__top">
            <span className="live-pad__switch">{i + 1}</span>
            <span className="live-pad__state">{p.state}</span>
            <Led on={p.tone !== 'off'} color={p.tone === 'off' ? 'green' : p.tone} size={10} />
          </span>
          <span className="live-pad__name">{p.label}</span>
          {roles[i]![1] && <span className="live-pad__hold">Hold: {roles[i]![1]}</span>}
        </button>
      ))}
      <span className="live-row__spacer" />
    </div>
  );
}

function LiveTuner() {
  const reading = useMeters().tuner;
  return (
    <div className="live-takeover live-takeover--tuner">
      <TunerDisplay reading={reading} muted />
      <p className="live-takeover__hint">Output muted · tap any switch to go back</p>
    </div>
  );
}

function LiveTap({ tempo }: { tempo: number }) {
  const period = 60 / Math.max(30, tempo);
  return (
    <button type="button" className="live-takeover live-takeover--tap" onClick={() => void live.tap()}>
      <span className="live-tap__pulse" style={{ animationDuration: `${period}s` }} aria-hidden="true" />
      <span className="live-tap__bpm">{tempo.toFixed(1)}</span>
      <span className="live-tap__unit">BPM</span>
      <span className="live-takeover__hint">Tap any switch in time (or click here) · hold a switch to go back</span>
    </button>
  );
}

function ExpressionGauge({ state }: { state: LiveState }) {
  const raw = useMeters().live?.expression ?? -1;
  const value = state.expression?.value ?? 0;
  return (
    <aside className={`live-exp${state.expression ? '' : ' is-idle'}`} aria-label="Expression pedal">
      <span className="live-exp__label">Expression</span>
      <div className="live-exp__track">
        <span className="live-exp__fill" style={{ height: `${value * 100}%` }} />
        {raw >= 0 && <span className="live-exp__raw" style={{ bottom: `${(raw / 127) * 100}%` }} title={`CC value ${raw}`} />}
      </div>
      <span className="live-exp__target">{state.expression ? state.expression.name : 'No pedal in the chain'}</span>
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
          <button type="button" className="btn" onClick={onClose}>
            Cancel
          </button>
          <button
            type="button"
            className="btn btn--accent"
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
      <label className="form__row">
        <span className="form__label">Preset</span>
        <Dropdown className="field" value={pick} onChange={(e) => setPick(e.target.value)}>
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
      <button type="button" className="btn btn--small is-learning" title="Waiting for the controller. Click to cancel" onClick={() => void live.learn(-1)}>
        {what === 4 ? 'Move the pedal…' : 'Press the switch…'}
      </button>
    ) : (
      <button
        type="button"
        className="btn btn--small btn--icon"
        title={what === 4 ? 'Learn: then move the pedal on your controller' : 'Learn: then press the switch on your controller'}
        onClick={() => void live.learn(what)}
      >
        <LearnIcon />
        Learn
      </button>
    );
  const number = (value: number, onChange: (n: number) => void, label: string, min = 0, max = 127) => (
    <input
      className="field live-setup__num"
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
        <button type="button" className="btn btn--accent" onClick={close}>
          Done
        </button>
      }
    >
      <div className="live-setup">
        <p className="live-setup__intro">Any MIDI pedalboard works. Press Learn, then the switch or pedal on your controller.</p>
        <div className="live-setup__grid">
          {profile.switches.map((s, i) => (
            <div key={i} className="live-setup__switch">
              <span className="live-pad__switch">{i + 1}</span>
              <Dropdown
                className="field"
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
        <div className="live-setup__options">
          <label className="form__row">
            <span className="form__label">Channel</span>
            <Dropdown className="field" value={profile.channel} onChange={(e) => set({ channel: Number(e.target.value) })}>
              <option value={0}>Any</option>
              {Array.from({ length: 16 }, (_, k) => (
                <option key={k + 1} value={k + 1}>
                  {k + 1}
                </option>
              ))}
            </Dropdown>
          </label>
          <label className="live-setup__check">
            <input type="checkbox" checked={profile.momentary} onChange={(e) => set({ momentary: e.target.checked })} />
            Momentary switches (they send a release)
          </label>
          <label className="live-setup__check">
            <input type="checkbox" checked={profile.holds} disabled={!profile.momentary} onChange={(e) => set({ holds: e.target.checked })} />
            Hold gestures, after
            {number(profile.holdMs, (n) => set({ holdMs: n }), 'Hold time in milliseconds', 250, 2000)}
            ms
          </label>
          <p className="live-setup__note">
            With hold gestures on, a tap acts when the switch is released. Program-change switches and latching switches act at once, and the mode is chosen on
            screen.
          </p>
        </div>
        <h3 className="live-setup__heading">Expression pedal</h3>
        <div className="live-setup__exp">
          <label className="form__row">
            <span className="form__label">CC</span>
            {number(profile.expressionCc, (n) => set({ expressionCc: n }), 'Expression CC', -1)}
          </label>
          {learnButton(4)}
          <label className="form__row">
            <span className="form__label">Drives</span>
            <Dropdown
              className="field"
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
        <div className="live-setup__cal">
          <div className="live-setup__range" aria-hidden="true">
            <span
              className="live-setup__span"
              style={{ left: `${(profile.expressionMin / 127) * 100}%`, right: `${100 - (profile.expressionMax / 127) * 100}%` }}
            />
            {state.calibrating && seen && (
              <span className="live-setup__seen" style={{ left: `${(seen[0] / 127) * 100}%`, right: `${100 - (seen[1] / 127) * 100}%` }} />
            )}
            {raw >= 0 && <span className="live-setup__now" style={{ left: `${(raw / 127) * 100}%` }} />}
          </div>
          <span className="live-setup__values">
            {profile.expressionMin}–{profile.expressionMax}
            {raw >= 0 ? ` · now ${raw}` : ''}
          </span>
          {state.calibrating ? (
            <>
              <button type="button" className="btn btn--small btn--accent" onClick={() => void live.calibrate(false, true).then(() => setSeen(null))}>
                Keep
              </button>
              <button type="button" className="btn btn--small" onClick={() => void live.calibrate(false, false).then(() => setSeen(null))}>
                Cancel
              </button>
            </>
          ) : (
            <button type="button" className="btn btn--small" onClick={() => void live.calibrate(true)} title="Rock the pedal heel to toe, then Keep">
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
        <button type="button" className="btn btn--accent" onClick={() => setMessage('')}>
          OK
        </button>
      }
    >
      <p>{message}</p>
    </Modal>
  );
}
