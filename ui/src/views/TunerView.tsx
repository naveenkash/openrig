// The tuner (F20), a stage tuner standing on the floor, with the reference app's
// two modes.
//
// Easy: a ring of LEDs shows how far off the note is, from -50 to +50
// cents; the note name sits in the middle; the arrows say which way to turn
// the peg and the round lamp turns green when the string is in tune.
//
// Advanced: a strobe (the input folded at the target pitch: it stands
// still in tune and drifts right when sharp), the cents and the exact
// target and input pitch, a scrolling pitch history, and the settings:
// reference A4, transposition, temperament and root.
//
// The On switch is the same control as the Bottom Bar's tuner button.
// While this view is open the tuner analyses even when it's switched off,
// so the display is live; only switching it on mutes the output.
import { useEffect, useRef } from 'react';
import { backend } from '../bridge/backend';
import type { TunerReading, TunerSettings } from '../bridge/types';
import { Led } from '../components/Controls';
import { ToggleArt } from '../components/KnobArt';
import { useMeters } from '../state/meters';
import { useRig } from '../state/rig';
import { useSetting } from '../state/settings';
import { NOTE_NAMES, TEMPERAMENTS, transposeLabel, useTunerSettings } from '../state/tuner';

export const IN_TUNE_CENTS = 2;

const LEDS = Array.from({ length: 21 }, (_, i) => (i - 10) * 5); // -50..+50 cents

export function TunerView() {
  const rig = useRig();
  const reading = useMeters().tuner;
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
    <div className={`tuner-unit${advanced ? ' tuner-unit--advanced' : ''}`}>
      <div className="tuner-unit__screw tuner-unit__screw--tl" />
      <div className="tuner-unit__screw tuner-unit__screw--tr" />
      <div className="tuner-unit__screw tuner-unit__screw--bl" />
      <div className="tuner-unit__screw tuner-unit__screw--br" />
      <div className="tuner-unit__side">
        <PanelSwitch label="Tuner" tip="Switch the tuner on or off" on={on} onToggle={() => rig.setGlobal('global.tuner', on ? 0 : 1)} led="green" />
        <div className="tuner-unit__caption">{on ? (mute ? 'Output muted' : 'Output live') : 'Off: display only'}</div>
      </div>
      {advanced ? <StrobeDisplay reading={reading} muted={on && mute} settings={settings} /> : <TunerDisplay reading={reading} muted={on && mute} />}
      <div className="tuner-unit__side">
        <PanelSwitch
          label="Mute"
          tip="Silence the output while you tune"
          on={mute}
          onToggle={() => rig.setGlobal('global.tunerMute', mute ? 0 : 1)}
          led="red"
        />
        <div className="tuner-unit__caption">A4 = {settings.reference} Hz</div>
      </div>
      <div className="tuner-unit__modes seg seg--inline" role="tablist" aria-label="Tuner mode">
        {(['easy', 'advanced'] as const).map((m) => (
          <button
            key={m}
            type="button"
            role="tab"
            aria-selected={mode === m}
            className={`seg__btn${mode === m ? ' is-on' : ''}`}
            title={m === 'easy' ? 'Easy: a simple needle and note name' : 'Advanced: strobe display, alternate tunings and temperaments'}
            onClick={() => setMode(m)}
          >
            {m === 'easy' ? 'Easy' : 'Advanced'}
          </button>
        ))}
      </div>
      {advanced && <TunerSettingsBar settings={settings} update={updateSettings} />}
      <div className="tuner-unit__brand">
        <span className="tuner-unit__logo">OpenRig</span> {advanced ? 'Strobe Tuner' : 'Stage Tuner'}
      </div>
    </div>
  );
}

function PanelSwitch({ label, tip, on, onToggle, led }: { label: string; tip: string; on: boolean; onToggle: () => void; led: 'green' | 'red' }) {
  return (
    <div className="tuner-switch">
      <Led on={on} color={led} size={12} />
      <button type="button" role="switch" aria-checked={on} aria-label={label} title={tip} className={`toggle__switch${on ? ' is-on' : ''}`} onClick={onToggle}>
        <ToggleArt />
      </button>
      <div className="tuner-switch__label">{label}</div>
    </div>
  );
}

export function TunerDisplay({ reading, muted }: { reading?: TunerReading; muted: boolean }) {
  const pitched = !!reading?.pitched && !!reading.note;
  const cents = pitched ? Math.max(-50, Math.min(50, reading!.cents ?? 0)) : 0;
  const inTune = pitched && Math.abs(cents) <= IN_TUNE_CENTS;
  const [letter, accidental] = pitched ? [reading!.note![0], reading!.note!.length > 1 ? '♯' : ''] : ['', ''];
  const status = !reading?.active ? 'No input' : pitched ? '' : 'Play a single string';

  return (
    <div className={`tuner-display${inTune ? ' is-in-tune' : ''}${pitched ? ' is-pitched' : ''}`} role="group" aria-label="Tuner display">
      <svg className="tuner-display__arc" viewBox="0 0 440 150" aria-hidden="true">
        <defs>
          <filter id="tuner-glow" x="-50%" y="-50%" width="200%" height="200%">
            <feGaussianBlur stdDeviation="3.2" result="blur" />
            <feMerge>
              <feMergeNode in="blur" />
              <feMergeNode in="SourceGraphic" />
            </feMerge>
          </filter>
        </defs>
        {/* Scale marks: every 10 cents, labelled at the ends and the middle. */}
        {[-50, -25, 0, 25, 50].map((c) => {
          const [x, y] = polar(c, 196);
          return (
            <text key={c} x={x} y={y} className="tuner-display__tick">
              {c === 0 ? '0' : c > 0 ? `+${c}` : `−${-c}`}
            </text>
          );
        })}
        {LEDS.map((c) => {
          // The lit LED moves smoothly: neighbours share the light.
          const intensity = pitched ? Math.max(0, 1 - Math.abs(cents - c) / 5) : 0;
          const color = c === 0 ? 'green' : Math.abs(c) <= 10 ? 'amber' : 'red';
          const [x, y] = polar(c, 168);
          const rotate = c * 1.1;
          const big = c === 0;
          return (
            <g key={c} transform={`translate(${x} ${y}) rotate(${rotate})`}>
              <rect x={big ? -5 : -3.5} y={big ? -17 : -13} width={big ? 10 : 7} height={big ? 34 : 26} rx="2.5" className="tuner-led" />
              {intensity > 0.02 && (
                <rect
                  x={big ? -5 : -3.5}
                  y={big ? -17 : -13}
                  width={big ? 10 : 7}
                  height={big ? 34 : 26}
                  rx="2.5"
                  className={`tuner-led is-lit is-${color}`}
                  style={{ opacity: intensity }}
                  filter="url(#tuner-glow)"
                />
              )}
            </g>
          );
        })}
      </svg>

      <div className="tuner-display__note" aria-live="polite">
        {pitched ? (
          <>
            <span className="tuner-display__letter">{letter}</span>
            <span className="tuner-display__marks">
              <span className="tuner-display__sharp">{accidental}</span>
              <span className="tuner-display__octave">{reading!.octave}</span>
            </span>
          </>
        ) : (
          <span className="tuner-display__idle">{status}</span>
        )}
      </div>

      <div className="tuner-display__lamps" aria-hidden="true">
        <span className={`tuner-arrow tuner-arrow--flat${pitched && cents < -IN_TUNE_CENTS ? ' is-lit' : ''}`} />
        <span className={`tuner-lamp${inTune ? ' is-lit' : ''}`} />
        <span className={`tuner-arrow tuner-arrow--sharp${pitched && cents > IN_TUNE_CENTS ? ' is-lit' : ''}`} />
      </div>

      <div className="tuner-display__readouts">
        <span>{pitched ? `${cents > 0 ? '+' : cents < 0 ? '−' : ''}${Math.abs(cents).toFixed(1)} ¢` : '— ¢'}</span>
        {muted && <span className="tuner-display__muted">Muted</span>}
        <span>{pitched && reading!.hz ? `${reading!.hz.toFixed(2)} Hz` : '— Hz'}</span>
      </div>
      <div className="tuner-display__glass" aria-hidden="true" />
    </div>
  );
}

// A point on the LED arc: centre (220, 200), 1 cent = 1.1 degrees.
function polar(cents: number, radius: number): [number, number] {
  const a = ((cents * 1.1 - 90) * Math.PI) / 180;
  return [220 + radius * Math.cos(a), 205 + radius * Math.sin(a)];
}

// ---------------------------------------------------------------- Advanced

const HISTORY = 150; // readings kept: 5 s at 30 per second

export function StrobeDisplay({ reading, muted, settings }: { reading?: TunerReading; muted: boolean; settings: TunerSettings }) {
  const pitched = !!reading?.pitched && !!reading.note;
  const cents = pitched ? Math.max(-50, Math.min(50, reading!.cents ?? 0)) : 0;
  const inTune = pitched && Math.abs(cents) <= IN_TUNE_CENTS;
  const canvas = useRef<HTMLCanvasElement>(null);

  // The pitch history, newest last. Updated once per reading (the guard
  // keeps a re-render from adding it twice).
  const history = useRef<(number | null)[]>([]);
  const seen = useRef<TunerReading | undefined>(undefined);
  if (reading !== seen.current) {
    seen.current = reading;
    history.current = [...history.current.slice(-(HISTORY - 1)), pitched ? cents : null];
  }

  useEffect(() => {
    const c = canvas.current;
    const ctx = c?.getContext('2d');
    if (!c || !ctx) return;
    drawStrobe(ctx, c.width, c.height, pitched ? reading!.strobe : undefined, inTune);
  });

  const [letter, accidental] = pitched ? [reading!.note![0], reading!.note!.length > 1 ? '♯' : ''] : ['', ''];
  const status = !reading?.active ? 'No input' : pitched ? '' : 'Play a single string';
  const signedCents = `${cents > 0 ? '+' : cents < 0 ? '−' : '±'}${Math.abs(cents).toFixed(1)}`;

  return (
    <div className={`tuner-display strobe${inTune ? ' is-in-tune' : ''}${pitched ? ' is-pitched' : ''}`} role="group" aria-label="Strobe tuner display">
      <div className="strobe__window">
        <canvas ref={canvas} className="strobe__canvas" width={868} height={128} aria-hidden="true" />
        <span className="strobe__index" aria-hidden="true" />
      </div>
      <div className="strobe__middle">
        <div className="strobe__note" aria-live="polite">
          {pitched ? (
            <>
              <span className="strobe__letter">{letter}</span>
              <span className="strobe__marks">
                <span>{accidental}</span>
                <span className="strobe__octave">{reading!.octave}</span>
              </span>
            </>
          ) : (
            <span className="tuner-display__idle">{status}</span>
          )}
        </div>
        <div className="strobe__readouts">
          <div className={`strobe__cents${pitched ? '' : ' is-idle'}`}>
            {pitched ? signedCents : '—'}
            <span className="strobe__unit">cents</span>
          </div>
          <dl className="strobe__facts">
            <dt>Target</dt>
            <dd>{pitched && reading!.target ? `${reading!.target.toFixed(2)} Hz` : '—'}</dd>
            <dt>Input</dt>
            <dd>{pitched && reading!.hz ? `${reading!.hz.toFixed(2)} Hz` : '—'}</dd>
            <dt>Scale</dt>
            <dd>
              {TEMPERAMENTS[settings.temperament]}
              {settings.temperament ? ` · ${NOTE_NAMES[settings.root]}` : ''}
            </dd>
          </dl>
        </div>
      </div>
      <PitchHistory values={history.current} />
      {muted && <span className="strobe__muted">Muted</span>}
      <div className="tuner-display__glass" aria-hidden="true" />
    </div>
  );
}

// Two bands of the folded waveform, like the discs of a mechanical strobe:
// the top band shows it once per two periods, the lower one at twice the
// density. Bright where the wave is high.
function drawStrobe(ctx: CanvasRenderingContext2D, w: number, h: number, strobe: number[] | undefined, inTune: boolean) {
  ctx.clearRect(0, 0, w, h);
  const bands = [
    { y: 6, h: h / 2 - 9, repeat: 4 },
    { y: h / 2 + 3, h: h / 2 - 9, repeat: 8 },
  ];
  const lit = inTune ? [109, 255, 166] : [255, 196, 77];
  for (const band of bands) {
    // The unlit segments.
    ctx.fillStyle = '#0d1113';
    ctx.fillRect(0, band.y, w, band.h);
    if (!strobe || strobe.length === 0) continue;
    const n = strobe.length;
    const cell = w / (n * band.repeat);
    for (let r = 0; r < band.repeat; r++)
      for (let i = 0; i < n; i++) {
        const v = Math.max(0, strobe[i]!);
        if (v < 0.05) continue;
        const a = Math.min(1, v * v * 1.15);
        ctx.fillStyle = `rgba(${lit[0]}, ${lit[1]}, ${lit[2]}, ${a.toFixed(3)})`;
        ctx.fillRect((r * n + i) * cell, band.y, Math.ceil(cell), band.h);
      }
  }
  // Segment lines: the printed grid of the strobe disc.
  ctx.fillStyle = 'rgba(0, 0, 0, 0.45)';
  for (let x = 0; x < w; x += 6) ctx.fillRect(x, 0, 1, h);
}

function PitchHistory({ values }: { values: (number | null)[] }) {
  const W = 434;
  const H = 62;
  const y = (c: number) => H / 2 - (Math.max(-50, Math.min(50, c)) / 50) * (H / 2 - 4);
  const x = (i: number) => W - (values.length - 1 - i) * (W / (HISTORY - 1));
  // Gaps where no note was heard break the line.
  const runs: string[] = [];
  let run = '';
  values.forEach((v, i) => {
    if (v === null) {
      if (run) runs.push(run);
      run = '';
    } else run += `${run ? 'L' : 'M'}${x(i).toFixed(1)} ${y(v).toFixed(1)} `;
  });
  if (run) runs.push(run);
  return (
    <svg className="strobe__history" viewBox={`0 0 ${W} ${H}`} aria-label="Pitch history" role="img">
      <rect x="0" y={y(IN_TUNE_CENTS)} width={W} height={y(-IN_TUNE_CENTS) - y(IN_TUNE_CENTS)} className="strobe__band" />
      {[-25, 25].map((c) => (
        <line key={c} x1="0" x2={W} y1={y(c)} y2={y(c)} className="strobe__grid" />
      ))}
      <line x1="0" x2={W} y1={H / 2} y2={H / 2} className="strobe__centre" />
      <text x="4" y="10" className="strobe__axis">
        +50
      </text>
      <text x="4" y={H - 3} className="strobe__axis">
        −50
      </text>
      {runs.map((d, i) => (
        <path key={i} d={d} className="strobe__trace" />
      ))}
    </svg>
  );
}

function TunerSettingsBar({ settings, update }: { settings: TunerSettings; update: (change: Partial<TunerSettings>) => void }) {
  const ref = settings.reference;
  return (
    <div className="tuner-settings" role="group" aria-label="Tuner settings">
      <div className="tuner-settings__item">
        <span className="tuner-settings__label">Reference A4</span>
        <div className="tuner-stepper">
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
          <span className="tuner-stepper__value" title="Double-click for 440 Hz" onDoubleClick={() => update({ reference: 440 })}>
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
      <label className="tuner-settings__item">
        <span className="tuner-settings__label">Tuning</span>
        <select className="field tuner-settings__select" value={settings.transpose} onChange={(e) => update({ transpose: Number(e.target.value) })}>
          {Array.from({ length: 25 }, (_, i) => 12 - i).map((s) => (
            <option key={s} value={s}>
              {transposeLabel(s)}
            </option>
          ))}
        </select>
      </label>
      <label className="tuner-settings__item">
        <span className="tuner-settings__label">Temperament</span>
        <select className="field tuner-settings__select" value={settings.temperament} onChange={(e) => update({ temperament: Number(e.target.value) })}>
          {TEMPERAMENTS.map((name, i) => (
            <option key={name} value={i}>
              {name}
            </option>
          ))}
        </select>
      </label>
      <label className="tuner-settings__item">
        <span className="tuner-settings__label">Root</span>
        <select
          className="field tuner-settings__select tuner-settings__select--short"
          value={settings.root}
          disabled={settings.temperament === 0}
          onChange={(e) => update({ root: Number(e.target.value) })}
        >
          {NOTE_NAMES.map((name, i) => (
            <option key={name} value={i}>
              {name}
            </option>
          ))}
        </select>
      </label>
    </div>
  );
}
