// Bottom bar (the reference app's Bottom Bar): input trim and meter, MIDI light,
// quick tuner, tempo, output level and meter.
import { btnClass, tempoValueClass } from '../ui/classes';
import { TempoIcon, TuningForkIcon } from '../components/icons';
import { useEffect, useRef, useState } from 'react';
import { backend } from '../bridge/backend';
import { Knob } from '../components/Knob';
import { useMidi } from '../state/midi';
import { MidiPanel } from './MidiPanel';
import { useMeters } from '../state/meters';
import { useRig } from '../state/rig';
import { useSetting } from '../state/settings';
import { IN_TUNE_CENTS } from './TunerDisplay';

function toDb(x: number) {
  return x > 0 ? 20 * Math.log10(x) : -100;
}

export function Meter({ which, vertical }: { which: 'in' | 'out'; vertical?: boolean }) {
  const meters = useMeters();
  const levels = meters[which];
  return (
    <div
      className={`group/meter flex flex-col gap-2 w-120 [&.is-vertical]:flex-row [&.is-vertical]:w-auto [&.is-vertical]:h-160 [&.is-vertical]:gap-3 ${vertical ? 'is-vertical' : ''}`}
      aria-hidden="true"
    >
      {levels.map((v, i) => {
        const db = toDb(v);
        const pct = Math.max(0, Math.min(100, ((db + 60) / 60) * 100));
        return (
          <div
            key={i}
            className="h-5 bg-[#050506] rounded-[3px] overflow-hidden [box-shadow:inset_0_1px_2px_#000,0_1px_0_rgba(255,255,255,0.05)] group-[.is-vertical]/meter:w-9 group-[.is-vertical]/meter:h-full group-[.is-vertical]/meter:flex group-[.is-vertical]/meter:items-end"
          >
            <div
              className={`h-full [background:linear-gradient(90deg,#1f8f48,#5fd474)] [box-shadow:0_0_6px_rgba(95,212,116,0.5)] [transition:width_0.05s_linear] [&.is-hot]:[background:linear-gradient(90deg,#1f8f48,#5fd474_60%,#e8c547)] [&&]:[&.is-clip]:[background:var(--danger)] [&.is-clip]:[box-shadow:0_0_6px_var(--danger)] group-[.is-vertical]/meter:w-full group-[.is-vertical]/meter:h-0 [&&&]:group-[.is-vertical]/meter:[background:linear-gradient(0deg,#1f8f48,#5fd474_70%,#e8c547)] ${db > -0.1 ? 'is-clip' : db > -6 ? 'is-hot' : ''}`}
              style={vertical ? { height: `${pct}%` } : { width: `${pct}%` }}
            />
          </div>
        );
      })}
    </div>
  );
}

function GlobalKnob({ id, label }: { id: string; label: string }) {
  const rig = useRig();
  const g = rig.rig?.globals.find((x) => x.id === id);
  if (!g) return null;
  return (
    <Knob
      param={{ ...g, kind: 'continuous', skew: 0 }}
      onChange={(v) => rig.setGlobal(id, v)}
      onGesture={(b) => rig.gesture(id, b)}
      look="flat"
      size={30}
      label={label}
    />
  );
}

const signed = (n: number) => (n > 0 ? `+${n}` : n < 0 ? `−${-n}` : '0');

// The reference app's quick tuner: the button switches the tuner on and off (the
// same switch as on the tuner itself); while it's on, a small readout
// shows the note, and clicking it opens the full tuner.
function QuickTuner() {
  const rig = useRig();
  const reading = useMeters().tuner;
  const on = (rig.rig?.globals.find((g) => g.id === 'global.tuner')?.value ?? 0) >= 0.5;
  const pitched = on && !!reading?.pitched && !!reading.note;
  const cents = pitched ? (reading!.cents ?? 0) : 0;
  const inTune = pitched && Math.abs(cents) <= IN_TUNE_CENTS;
  return (
    <div className="flex items-center gap-6">
      <button
        type="button"
        className={`${btnClass} is-small is-icon ${on ? 'is-on' : ''}`}
        aria-pressed={on}
        title={on ? 'Switch the tuner off' : 'Switch the tuner on: shows the note you play here'}
        onClick={() => rig.setGlobal('global.tuner', on ? 0 : 1)}
      >
        <TuningForkIcon />
        Tuner
      </button>
      {on && (
        <button
          type="button"
          className={`group/quickTunerReadout flex items-center gap-8 h-26 py-0 px-9 border-0 rounded-[5px] cursor-pointer [background:var(--well)] [box-shadow:var(--recess)] text-ink ${inTune ? 'is-in-tune' : ''}`}
          title="Open the tuner"
          onClick={() => rig.select({ kind: 'tuner' })}
        >
          <span className="min-w-20 font-display text-[17px] font-bold text-center group-[.is-in-tune]/quickTunerReadout:text-[#8dffb6] group-[.is-in-tune]/quickTunerReadout:[text-shadow:0_0_8px_rgba(67,209,122,0.7)]">
            {pitched ? reading!.note!.replace('#', '♯') : '–'}
          </span>
          <span className="flex gap-3" aria-hidden="true">
            {[-20, -10, 0, 10, 20].map((c) => (
              <span
                key={c}
                className={`w-4 h-12 rounded-[2px] bg-[#24272b] [&.is-lit]:[background:#ff4b3b] [&.is-lit]:[box-shadow:0_0_5px_rgba(255,75,59,0.8)] [&.is-centre.is-lit]:[background:#4dff8e] [&.is-centre.is-lit]:[box-shadow:0_0_5px_rgba(77,255,142,0.8)] ${c === 0 ? 'is-centre' : ''} ${pitched && Math.abs(cents - c) < 5 ? 'is-lit' : ''}`}
              />
            ))}
          </span>
          <span className="min-w-22 text-[11px] tabular-nums text-muted text-right">{pitched ? signed(Math.round(cents)) : ''}</span>
        </button>
      )}
    </div>
  );
}

// The reference app's MIDI light: flashes as messages arrive; click it for the
// MIDI control panel.
function MidiButton() {
  const [open, setOpen] = useState(false);
  return (
    <>
      <MidiLight onClick={() => setOpen(true)} />
      {open && <MidiPanel onClose={() => setOpen(false)} />}
    </>
  );
}

function MidiLight({ onClick }: { onClick: () => void }) {
  const count = useMeters().midi ?? 0;
  const { state, learning } = useMidi();
  const [lit, setLit] = useState(false);
  const last = useRef(count);
  useEffect(() => {
    if (count === last.current) return;
    last.current = count;
    setLit(true);
    const t = window.setTimeout(() => setLit(false), 140);
    return () => window.clearTimeout(t);
  }, [count]);
  const assigned = state.preset.length + state.global.length + Object.keys(state.programs).length;
  return (
    <button
      type="button"
      className={`group/midiLight flex items-center gap-6 h-24 py-0 pr-8 pl-7 [border:1px_solid_#000] rounded-[5px] cursor-pointer font-display text-[11.5px] font-bold tracking-[0.12em] text-muted [background:var(--well)] [box-shadow:var(--recess)] [transition:color_0.12s] hover:text-ink [&.is-learning]:text-[#f7d27a] ${lit ? 'is-lit' : ''} ${learning ? 'is-learning' : ''}`}
      title={`MIDI control${assigned ? ` · ${assigned} assignment${assigned === 1 ? '' : 's'}` : ''}`}
      aria-label="MIDI control"
      onClick={onClick}
    >
      <span
        className="size-7 rounded-[50%] [background:radial-gradient(circle_at_40%_35%,#3a2420,#1a0e0c)] [box-shadow:inset_0_1px_1px_rgba(0,0,0,0.8),0_1px_0_rgba(255,255,255,0.06)] group-[.is-lit]/midiLight:[background:radial-gradient(circle_at_40%_35%,#fff2ec,#ff5a40_50%,#a3200e)] group-[.is-lit]/midiLight:[box-shadow:0_0_6px_1px_rgba(255,90,64,0.8)] group-[.is-learning]/midiLight:[animation:learn-led_0.9s_ease-in-out_infinite] motion-reduce:group-[.is-learning]/midiLight:[animation:none]"
        aria-hidden="true"
      />
      MIDI
    </button>
  );
}

// The reference app's BPM box and TAP button. Drag the number up or down (Shift
// for tenths), scroll it, or double-click to type; four taps or more set the
// tempo. In a plugin the host's tempo wins, so it's shown but not used.
export function TempoControl() {
  const rig = useRig();
  const tempo = rig.rig?.tempo ?? 120;
  const [editing, setEditing] = useState<string | null>(null);
  const drag = useRef<{ y: number; bpm: number } | null>(null);
  const fromPreset = useSetting('tempoSource', 'global')[0] === 'preset';
  const set = (bpm: number) => void backend.invoke('setTempo', { bpm: Math.round(Math.min(300, Math.max(40, bpm)) * 10) / 10 });
  const commit = () => {
    if (editing !== null && Number.isFinite(Number(editing))) set(Number(editing));
    setEditing(null);
  };
  return (
    <div className="flex items-center gap-6" title={rig.rig?.isStandalone ? 'Tempo' : 'Tempo (the host’s tempo is used when it sends one)'}>
      <span className="font-display text-[11px] font-bold tracking-[0.12em] text-faint">BPM</span>
      {editing !== null ? (
        <input
          className={`${tempoValueClass} w-58 text-center cursor-text [outline:none]`}
          aria-label="Tempo in BPM"
          autoFocus
          value={editing}
          onChange={(e) => setEditing(e.target.value.replace(/[^0-9.]/g, ''))}
          onBlur={commit}
          onKeyDown={(e) => {
            if (e.key === 'Enter') commit();
            if (e.key === 'Escape') setEditing(null);
          }}
        />
      ) : (
        <span
          className={`${tempoValueClass} ${fromPreset ? 'is-preset' : ''}`}
          title={fromPreset ? 'Tempo comes from the preset (Preferences)' : undefined}
          role="spinbutton"
          tabIndex={0}
          aria-label="Tempo"
          aria-valuenow={tempo}
          aria-valuemin={40}
          aria-valuemax={300}
          onDoubleClick={() => setEditing(tempo.toFixed(1))}
          onPointerDown={(e) => {
            e.currentTarget.setPointerCapture(e.pointerId);
            drag.current = { y: e.clientY, bpm: tempo };
          }}
          onPointerMove={(e) => {
            if (!drag.current) return;
            const per = e.shiftKey ? 0.1 : 0.5;
            set(drag.current.bpm + Math.round((drag.current.y - e.clientY) * per * 10) / 10);
          }}
          onPointerUp={() => (drag.current = null)}
          onWheel={(e) => set(tempo + (e.deltaY < 0 ? 1 : -1) * (e.shiftKey ? 0.1 : 1))}
          onKeyDown={(e) => {
            if (e.key === 'ArrowUp') set(tempo + (e.shiftKey ? 0.1 : 1));
            if (e.key === 'ArrowDown') set(tempo - (e.shiftKey ? 0.1 : 1));
            if (e.key === 'Enter') setEditing(tempo.toFixed(1));
          }}
        >
          {tempo.toFixed(1)}
        </span>
      )}
      <button
        type="button"
        className={`${btnClass} is-small is-icon [&&&]:py-3 [&&&]:px-9`}
        title="Tap tempo: click in time with the song to set the BPM"
        onClick={() => void backend.invoke('tapTempo')}
      >
        <TempoIcon />
        Tap
      </button>
    </div>
  );
}

export function BottomBar() {
  const rig = useRig();
  return (
    <footer className="bottomBar [grid-column:1_/_-1] [grid-row:4] [background-color:var(--frame-1)] [background-image:linear-gradient(rgba(255,255,255,0.035),rgba(0,0,0,0.18))] flex items-center gap-18 py-0 px-14 [border-top:1px_solid_#000] [box-shadow:var(--bevel),0_-2px_6px_rgba(0,0,0,0.4)] relative z-3">
      <div className="flex items-center gap-10">
        <GlobalKnob id="global.inputTrim" label="Input" />
        <Meter which="in" />
      </div>
      <div className="flex items-center gap-10">
        <MidiButton />
        <QuickTuner />
        <TempoControl />
      </div>
      <div className="flex-1" />
      <div className="flex items-center gap-10">
        <span className="text-muted text-[11px] tabular-nums">
          {rig.rig ? `${(rig.rig.sampleRate / 1000).toFixed(1)} kHz` : ''}
          {rig.rig && rig.rig.latency > 0 ? ` · ${rig.rig.latency} smp latency` : ''}
        </span>
      </div>
      <div className="flex items-center gap-10">
        <Meter which="out" />
        <GlobalKnob id="global.outputLevel" label="Output" />
      </div>
    </footer>
  );
}
