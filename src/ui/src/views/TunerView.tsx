// The tuner (F20): a rack tuner in a flight case, with the reference app's
// two modes.
//
// Easy: one unit. A row of bars is the scale from -50 to +50 cents; the lit
// ones show where the note is, and the wide bar in the middle turns green
// when the string is in tune. The note name sits above the bars, with an
// arrow on the side the peg has to go.
//
// Advanced: the same bars become a strobe (the input folded at the target
// pitch: it stands still in tune and drifts right when sharp), and a second
// unit below holds the reference A4, the transposition, a scrolling pitch
// history, the exact target and input pitch, and the temperament and root.
//
// Power is the same control as the Bottom Bar's tuner button. While this
// view is open the tuner analyses even when it's switched off, so the
// display is live; only switching it on mutes the output.
//
// TunerDisplay (the LED arc) is the Live Mode's tuner.
import { segBtnClass, segClass } from '../ui/classes';
import { useEffect, useRef, type ReactNode } from 'react';
import { backend } from '../bridge/backend';
import type { TunerReading, TunerSettings } from '../bridge/types';
import { useMeter } from '../state/meters';
import { useRig } from '../state/rig';
import { useSetting } from '../state/settings';
import { NOTE_NAMES, TEMPERAMENTS, transposeLabel, useTunerSettings } from '../state/tuner';
import { Dropdown } from '../components/Dropdown';
import { HISTORY, IN_TUNE_CENTS, PitchHistory, TunerWindow } from './TunerDisplay';

export function TunerView() {
  const rig = useRig();
  const reading = useMeter((m) => m.tuner);
  const [mode, setMode] = useSetting<'easy' | 'advanced'>('tunerMode', 'easy');
  const [settings, updateSettings] = useTunerSettings();
  const on = (rig.rig?.globals.find((g) => g.id === 'global.tuner')?.value ?? 0) >= 0.5;
  const mute = (rig.rig?.globals.find((g) => g.id === 'global.tunerMute')?.value ?? 1) >= 0.5;
  const advanced = mode === 'advanced';

  useEffect(() => {
    void backend.invoke('setTunerView', { open: true });
    return () => void backend.invoke('setTunerView', { open: false });
  }, []);

  return (
    <div className={`tuner-rig${advanced ? '' : ' tuner-rig--single'}`}>
      <div className="tuner-case">
        <span className="tuner-case__latch tuner-case__latch--left" aria-hidden="true" />
        <span className="tuner-case__latch tuner-case__latch--right" aria-hidden="true" />
        <RackUnit>
          <PanelKey
            label="Power"
            tip="Switch the tuner on or off"
            on={on}
            onToggle={() => rig.setGlobal('global.tuner', on ? 0 : 1)}
            lamp="green"
            caption={on ? (mute ? 'Output muted' : 'Output live') : 'Display only'}
          />
          <TunerWindow reading={reading} muted={on && mute} strobe={advanced} />
          <PanelKey
            label="Mute"
            tip="Silence the output while you tune"
            on={mute}
            onToggle={() => rig.setGlobal('global.tunerMute', mute ? 0 : 1)}
            lamp="red"
            caption={`A4 = ${settings.reference} Hz`}
          />
        </RackUnit>
        {advanced && (
          <RackUnit lower>
            <TunerSettingsPanel reading={reading} settings={settings} update={updateSettings} />
          </RackUnit>
        )}
      </div>
      <div className={`tunerUnitModes p-3 gap-3 ${segClass} is-inline`} role="tablist" aria-label="Tuner mode">
        {(['easy', 'advanced'] as const).map((m) => (
          <button
            key={m}
            type="button"
            role="tab"
            aria-selected={mode === m}
            className={`${segBtnClass} ${mode === m ? 'is-on' : ''}`}
            title={m === 'easy' ? 'Easy: the note and how far off it is' : 'Advanced: strobe display, alternate tunings and temperaments'}
            onClick={() => setMode(m)}
          >
            {m === 'easy' ? 'Easy' : 'Advanced'}
          </button>
        ))}
      </div>
    </div>
  );
}

// One rack unit: a panel between two ears, each with its two rack screws and a handle.
function RackUnit({ lower, children }: { lower?: boolean; children: ReactNode }) {
  const ear = (side: string) => (
    <span className={`tuner-unit__ear tuner-unit__ear--${side}`} aria-hidden="true">
      <span className="tuner-unit__bolt" />
      <span className="tuner-unit__handle" />
      <span className="tuner-unit__bolt" />
    </span>
  );
  return (
    <div
      className={`tuner-unit${lower ? ' tuner-unit--lower tuner-settings' : ''}`}
      role={lower ? 'group' : undefined}
      aria-label={lower ? 'Tuner settings' : undefined}
    >
      {ear('left')}
      {children}
      {ear('right')}
    </div>
  );
}

// A square panel key with a lamp behind its top edge.
function PanelKey({
  label,
  tip,
  on,
  onToggle,
  lamp,
  caption,
}: {
  label: string;
  tip: string;
  on: boolean;
  onToggle: () => void;
  lamp: 'green' | 'red';
  caption: string;
}) {
  return (
    <div className="tuner-key">
      <div className="tuner-key__label">{label}</div>
      <button
        type="button"
        role="switch"
        aria-checked={on}
        aria-label={label}
        title={tip}
        className={`tuner-key__cap tuner-key__cap--${lamp}${on ? ' is-on' : ''}`}
        onClick={onToggle}
      >
        <span className="tuner-key__lamp" />
      </button>
      <div className="tuner-key__caption">{caption}</div>
    </div>
  );
}

// ---------------------------------------------------------------- Advanced

// The lower unit: reference and transposition, the pitch history, the
// exact figures, temperament and root. The settings are windows showing
// their value; click one to change it.
function TunerSettingsPanel({
  reading,
  settings,
  update,
}: {
  reading?: TunerReading;
  settings: TunerSettings;
  update: (change: Partial<TunerSettings>) => void;
}) {
  const ref = settings.reference;
  const pitched = !!reading?.pitched && !!reading.note;
  const cents = pitched ? Math.max(-50, Math.min(50, reading!.cents ?? 0)) : 0;

  // The pitch history, newest last. Updated once per reading (the guard
  // keeps a re-render from adding it twice).
  const history = useRef<(number | null)[]>([]);
  const seen = useRef<TunerReading | undefined>(undefined);
  if (reading !== seen.current) {
    seen.current = reading;
    history.current = [...history.current.slice(-(HISTORY - 1)), pitched ? cents : null];
  }

  return (
    <>
      <div className="tuner-fields">
        <div className="tuner-field">
          <span className="tuner-field__label">Ref</span>
          <div className="tuner-stepper tuner-lcd tunerLcd">
            <button
              type="button"
              className="tuner-stepper__btn"
              aria-label="Lower the reference"
              title="Lower the reference pitch by 1 Hz"
              disabled={ref <= 415}
              onClick={() => update({ reference: ref - 1 })}
            >
              −
            </button>
            <span className="tuner-stepper__value" title="A4, in Hz. Double-click for 440." onDoubleClick={() => update({ reference: 440 })}>
              {ref} Hz
            </span>
            <button
              type="button"
              className="tuner-stepper__btn"
              aria-label="Raise the reference"
              title="Raise the reference pitch by 1 Hz"
              disabled={ref >= 466}
              onClick={() => update({ reference: ref + 1 })}
            >
              +
            </button>
          </div>
        </div>
        <label className="tuner-field">
          <Dropdown
            className="tuner-lcd tunerLcd tuner-lcd--select"
            title="Tuning: how far the strings are tuned from concert pitch"
            value={settings.transpose}
            onChange={(e) => update({ transpose: Number(e.target.value) })}
          >
            {Array.from({ length: 25 }, (_, i) => 12 - i).map((s) => (
              <option key={s} value={s}>
                {transposeLabel(s)}
              </option>
            ))}
          </Dropdown>
          <span className="tuner-field__label">Transp</span>
        </label>
      </div>
      <div className="tuner-screen">
        <PitchHistory values={history.current} />
      </div>
      <div className="tuner-screen tuner-screen--facts">
        <div className={`strobe__cents${pitched ? '' : ' is-idle'}${pitched && Math.abs(cents) <= IN_TUNE_CENTS ? ' is-in-tune' : ''}`}>
          {pitched ? `${cents > 0 ? '+' : cents < 0 ? '−' : '±'}${Math.abs(cents).toFixed(1)}` : '—'}
          <span className="strobe__unit">cents</span>
        </div>
        <dl className="strobe__facts">
          <dt>Target</dt>
          <dd>{pitched && reading!.target ? `${reading!.target.toFixed(2)} Hz` : '—'}</dd>
          <dt>Input</dt>
          <dd>{pitched && reading!.hz ? `${reading!.hz.toFixed(2)} Hz` : '—'}</dd>
        </dl>
      </div>
      <div className="tuner-fields">
        <label className="tuner-field">
          <span className="tuner-field__label">Temp</span>
          <Dropdown
            className="tuner-lcd tunerLcd tuner-lcd--select"
            title="Temperament"
            value={settings.temperament}
            onChange={(e) => update({ temperament: Number(e.target.value) })}
          >
            {TEMPERAMENTS.map((name, i) => (
              <option key={name} value={i}>
                {name}
              </option>
            ))}
          </Dropdown>
        </label>
        <label className="tuner-field">
          <Dropdown
            className="tuner-lcd tunerLcd tuner-lcd--select"
            title="The temperament's root note"
            value={settings.root}
            disabled={settings.temperament === 0}
            onChange={(e) => update({ root: Number(e.target.value) })}
          >
            {NOTE_NAMES.map((name, i) => (
              <option key={name} value={i}>
                {name}
              </option>
            ))}
          </Dropdown>
          <span className="tuner-field__label">Root</span>
        </label>
      </div>
    </>
  );
}
