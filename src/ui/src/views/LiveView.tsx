// Live Mode (F23; the reference app manual §4.1.3): the whole window becomes a
// stage view for a footswitch controller. Top row: the bank of four
// presets. Bottom row: the first four stomps (or the looper's buttons in
// Looper mode). A green bar marks the row the switches drive. The current
// preset's name is big enough to read from the floor.
//
// The switches are handled in C++ (engine/Live.h). Here the pads can be
// clicked, the keys 1-4 tap them, and ← → change bank.
import { btnClass, liveClass, liveIconClass, liveTakeoverClass, liveTakeoverHintClass } from '../ui/classes';
import { useEffect, useRef, useState, type CSSProperties } from 'react';
import { backend } from '../bridge/backend';
import type { LiveModeName, LiveState } from '../bridge/types';
import { Led } from '../components/Controls';
import { comboHint, live, useLive } from '../state/live';
import { useMeter } from '../state/meters';
import { padNumber } from '../state/presets';
import { setMode as setAppMode } from '../state/mode';
import { TunerDisplay } from './TunerDisplay';
import { ControllerIcon } from '../components/icons';
import { CATEGORY_COLORS, LiveErrors, LooperRow, PresetRow, StompRow, tapSwitch } from './LiveRows';
import { LiveSetup } from './LiveSetup';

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
            {state.slots.find((s) => s.current) ? ` · ${padNumber(state.slots.find((s) => s.current)?.program ?? 0)}` : ''}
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

// ------------------------------------------------------------- rows

function LiveTuner() {
  const reading = useMeter((m) => m.tuner);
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
  const raw = useMeter((m) => m.live?.expression) ?? -1;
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
