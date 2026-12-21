// Bottom bar (the reference app's Bottom Bar): input trim and meter, MIDI light,
// quick tuner, tempo, output level and meter.
import { TempoIcon, TuningForkIcon } from './icons';
import { useEffect, useRef, useState } from 'react';
import { backend } from '../bridge/backend';
import { Knob } from '../components/Knob';
import { useMidi } from '../state/midi';
import { MidiPanel } from './MidiPanel';
import { useMeters } from '../state/meters';
import { useRig } from '../state/rig';
import { useSetting } from '../state/settings';
import { IN_TUNE_CENTS } from './TunerView';

function toDb(x: number) {
  return x > 0 ? 20 * Math.log10(x) : -100;
}

export function Meter({ which, vertical }: { which: 'in' | 'out'; vertical?: boolean }) {
  const meters = useMeters();
  const levels = meters[which];
  return (
    <div className={`meter${vertical ? ' meter--vertical' : ''}`} aria-hidden="true">
      {levels.map((v, i) => {
        const db = toDb(v);
        const pct = Math.max(0, Math.min(100, ((db + 60) / 60) * 100));
        return (
          <div key={i} className="meter__bar">
            <div
              className={`meter__fill${db > -0.1 ? ' is-clip' : db > -6 ? ' is-hot' : ''}`}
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
    <div className="quick-tuner">
      <button
        type="button"
        className={`btn btn--small btn--icon${on ? ' btn--on' : ''}`}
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
          className={`quick-tuner__readout${inTune ? ' is-in-tune' : ''}`}
          title="Open the tuner"
          onClick={() => rig.select({ kind: 'tuner' })}
        >
          <span className="quick-tuner__note">{pitched ? reading!.note!.replace('#', '♯') : '–'}</span>
          <span className="quick-tuner__scale" aria-hidden="true">
            {[-20, -10, 0, 10, 20].map((c) => (
              <span key={c} className={`quick-tuner__seg${c === 0 ? ' is-centre' : ''}${pitched && Math.abs(cents - c) < 5 ? ' is-lit' : ''}`} />
            ))}
          </span>
          <span className="quick-tuner__cents">{pitched ? signed(Math.round(cents)) : ''}</span>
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
      className={`midi-light${lit ? ' is-lit' : ''}${learning ? ' is-learning' : ''}`}
      title={`MIDI control${assigned ? ` · ${assigned} assignment${assigned === 1 ? '' : 's'}` : ''}`}
      aria-label="MIDI control"
      onClick={onClick}
    >
      <span className="midi-light__led" aria-hidden="true" />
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
    <div className="tempo" title={rig.rig?.isStandalone ? 'Tempo' : 'Tempo (the host’s tempo is used when it sends one)'}>
      <span className="tempo__label">BPM</span>
      {editing !== null ? (
        <input
          className="tempo__value tempo__input"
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
          className={`tempo__value${fromPreset ? ' is-preset' : ''}`}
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
        className="btn btn--small btn--icon tempo__tap"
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
    <footer className="bottom-bar">
      <div className="bottom-bar__group">
        <GlobalKnob id="global.inputTrim" label="Input" />
        <Meter which="in" />
      </div>
      <div className="bottom-bar__group">
        <MidiButton />
        <QuickTuner />
        <TempoControl />
      </div>
      <div className="bottom-bar__spacer" />
      <div className="bottom-bar__group">
        <span className="bottom-bar__info">
          {rig.rig ? `${(rig.rig.sampleRate / 1000).toFixed(1)} kHz` : ''}
          {rig.rig && rig.rig.latency > 0 ? ` · ${rig.rig.latency} smp latency` : ''}
        </span>
      </div>
      <div className="bottom-bar__group">
        <Meter which="out" />
        <GlobalKnob id="global.outputLevel" label="Output" />
      </div>
    </footer>
  );
}
