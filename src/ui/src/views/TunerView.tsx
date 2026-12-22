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
import { segBtnClass, segClass, tunerArrowClass, tunerDisplayGlassClass, tunerDisplayIdleClass, tunerDisplayMutedClass, tunerLedClass } from '../ui/classes';
import { useEffect, useRef, type ReactNode } from 'react';
import { backend } from '../bridge/backend';
import type { TunerReading, TunerSettings } from '../bridge/types';
import { useMeters } from '../state/meters';
import { useRig } from '../state/rig';
import { useSetting } from '../state/settings';
import { NOTE_NAMES, TEMPERAMENTS, transposeLabel, useTunerSettings } from '../state/tuner';
import { Dropdown } from '../components/Dropdown';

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

const BARS = 81; // one every 1.25 cents, the 41st is the centre

// The display window: the note over a row of bars.
function TunerWindow({ reading, muted, strobe }: { reading?: TunerReading; muted: boolean; strobe: boolean }) {
  const pitched = !!reading?.pitched && !!reading.note;
  const cents = pitched ? Math.max(-50, Math.min(50, reading!.cents ?? 0)) : 0;
  const inTune = pitched && Math.abs(cents) <= IN_TUNE_CENTS;
  const canvas = useRef<HTMLCanvasElement>(null);

  useEffect(() => {
    const c = canvas.current;
    const ctx = c?.getContext('2d');
    if (!c || !ctx) return;
    drawBars(ctx, c.width, c.height, pitched ? (strobe ? { strobe: reading!.strobe ?? [] } : { cents }) : undefined, inTune);
  });

  const [letter, accidental] = pitched ? [reading!.note![0], reading!.note!.length > 1 ? '♯' : ''] : ['', ''];
  const status = !reading?.active ? 'No input' : pitched ? '' : 'Play a single string';
  return (
    <div
      className={`tuner-window tunerWindow ${inTune ? 'is-in-tune' : ''} ${pitched ? 'is-pitched' : ''}`}
      role="group"
      aria-label={strobe ? 'Strobe tuner display' : 'Tuner display'}
    >
      <div className="tuner-window__name">
        Open<b>Rig</b> {strobe ? 'Strobe' : 'Tuner'}
      </div>
      <div className="tuner-window__top">
        <span className="tuner-window__figure">{pitched ? `${cents > 0 ? '+' : cents < 0 ? '−' : '±'}${Math.abs(cents).toFixed(1)} ¢` : '— ¢'}</span>
        <span className={`${tunerArrowClass} is-flat ${pitched && cents < -IN_TUNE_CENTS ? 'is-lit' : ''}`} aria-hidden="true" />
        <div className="tuner-window__note" aria-live="polite">
          {pitched ? (
            <>
              <span className="tuner-window__letter">{letter}</span>
              <span className="tuner-window__marks">
                <span>{accidental}</span>
                <span className="tuner-window__octave">{reading!.octave}</span>
              </span>
            </>
          ) : (
            <span className={tunerDisplayIdleClass}>{status}</span>
          )}
        </div>
        <span className={`${tunerArrowClass} is-sharp ${pitched && cents > IN_TUNE_CENTS ? 'is-lit' : ''}`} aria-hidden="true" />
        <span className="tuner-window__figure tuner-window__figure--right">
          {muted && <span className={tunerDisplayMutedClass}>Muted</span>}
          {pitched && reading!.hz ? `${reading!.hz.toFixed(2)} Hz` : '— Hz'}
        </span>
      </div>
      <canvas ref={canvas} className={strobe ? 'tuner-window__bars strobe__canvas' : 'tuner-window__bars'} width={1080} height={168} aria-hidden="true" />
      <div className={tunerDisplayGlassClass} aria-hidden="true" />
    </div>
  );
}

// The row of bars, tallest and brightest in the middle. With cents, the bars
// are a scale and the ones at the note's place are lit. With a strobe, each
// bar is as bright as the folded waveform there (four periods across the
// window), so the pattern stands still in tune and drifts when not.
function drawBars(ctx: CanvasRenderingContext2D, w: number, h: number, show: { cents: number } | { strobe: number[] } | undefined, inTune: boolean) {
  ctx.clearRect(0, 0, w, h);
  const mid = (BARS - 1) / 2;
  const pitch = w / BARS;
  const colour = (c: number) => (inTune ? [109, 255, 166] : Math.abs(c) <= 15 ? [255, 204, 77] : [255, 92, 72]);
  for (let i = 0; i < BARS; i++) {
    const off = Math.abs(i - mid) / mid; // 0 in the middle, 1 at the ends
    const centre = i === mid;
    const height = h * (centre ? 1 : 0.9 - 0.42 * off * off);
    const width = centre ? pitch * 1.7 : pitch * 0.3;
    const x = (i + 0.5) * pitch - width / 2;
    const y = (h - height) / 2;
    const fade = 1 - off * off * 0.9;
    ctx.shadowBlur = 0;
    ctx.fillStyle = centre ? 'rgba(150, 152, 156, 0.6)' : `rgba(214, 216, 220, ${(0.07 + 0.2 * fade).toFixed(3)})`;
    ctx.fillRect(x, y, width, height);
    if (!show) continue;
    const c = (i - mid) * (50 / mid);
    let level: number;
    let rgb: number[];
    if ('cents' in show) {
      level = centre ? (inTune ? 1 : 0) : Math.max(0, 1 - Math.abs(show.cents - c) / 3.2);
      rgb = colour(show.cents);
    } else {
      const n = show.strobe.length;
      const v = n ? Math.max(0, show.strobe[Math.floor((i / BARS) * n * 2) % n]!) : 0;
      level = centre ? (inTune ? 1 : 0) : Math.min(1, v * v * 1.15) * (0.35 + 0.65 * fade);
      rgb = inTune ? [109, 255, 166] : [255, 204, 77];
    }
    if (level < 0.03) continue;
    ctx.shadowColor = `rgba(${rgb[0]}, ${rgb[1]}, ${rgb[2]}, 0.9)`;
    ctx.shadowBlur = 14;
    ctx.fillStyle = `rgba(${rgb[0]}, ${rgb[1]}, ${rgb[2]}, ${level.toFixed(3)})`;
    ctx.fillRect(x, y, width, height);
  }
  ctx.shadowBlur = 0;
}

export function TunerDisplay({ reading, muted }: { reading?: TunerReading; muted: boolean }) {
  const pitched = !!reading?.pitched && !!reading.note;
  const cents = pitched ? Math.max(-50, Math.min(50, reading!.cents ?? 0)) : 0;
  const inTune = pitched && Math.abs(cents) <= IN_TUNE_CENTS;
  const [letter, accidental] = pitched ? [reading!.note![0], reading!.note!.length > 1 ? '♯' : ''] : ['', ''];
  const status = !reading?.active ? 'No input' : pitched ? '' : 'Play a single string';

  return (
    <div
      className={`group/tunerDisplay relative h-256 rounded-[12px] overflow-hidden [background:radial-gradient(ellipse_80%_70%_at_50%_35%,#10161a,#050607_75%)] [box-shadow:inset_0_3px_12px_rgba(0,0,0,0.95),inset_0_0_0_1px_#000,0_0_0_5px_#121316,0_0_0_6px_rgba(255,255,255,0.07),0_-1px_0_6px_rgba(0,0,0,0.5)] group-[.is-tuner]/liveTakeover:w-520 group-[.is-tuner]/liveTakeover:max-w-[70%] group-[.is-tuner]/liveTakeover:[transform:scale(1.3)] [&&]:group-[.is-tuner]/liveTakeover:[transform-origin:center] group-[.is-tuner]/liveTakeover:my-44 group-[.is-tuner]/liveTakeover:mx-0 ${inTune ? 'is-in-tune' : ''} ${pitched ? 'is-pitched' : ''}`}
      role="group"
      aria-label="Tuner display"
    >
      <svg className="absolute left-8 right-8 top-2 w-[calc(100%_-_16px)]" viewBox="0 0 440 150" aria-hidden="true">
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
            <text
              key={c}
              x={x}
              y={y}
              className="[fill:rgba(236,232,223,0.36)] [font:600_11px_Inter,sans-serif] [text-anchor:middle] [dominant-baseline:middle]"
            >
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
              <rect x={big ? -5 : -3.5} y={big ? -17 : -13} width={big ? 10 : 7} height={big ? 34 : 26} rx="2.5" className={tunerLedClass} />
              {intensity > 0.02 && (
                <rect
                  x={big ? -5 : -3.5}
                  y={big ? -17 : -13}
                  width={big ? 10 : 7}
                  height={big ? 34 : 26}
                  rx="2.5"
                  className={`${tunerLedClass} is-lit is-${color}`}
                  style={{ opacity: intensity }}
                  filter="url(#tuner-glow)"
                />
              )}
            </g>
          );
        })}
      </svg>

      <div
        className="absolute left-0 right-0 top-74 h-112 flex items-center justify-center font-display font-bold leading-none text-[#f1ece1]"
        aria-live="polite"
      >
        {pitched ? (
          <>
            <span className="text-[112px] [text-shadow:0_0_22px_rgba(255,244,220,0.22)] [transition:color_0.15s,text-shadow_0.15s] group-[.is-in-tune]/tunerDisplay:text-[#c4ffd8] group-[.is-in-tune]/tunerDisplay:[text-shadow:0_0_26px_rgba(67,209,122,0.75),0_0_6px_rgba(67,209,122,0.6)]">
              {letter}
            </span>
            <span className="flex flex-col justify-between h-84 ml-4 w-26">
              <span className="text-[34px]">{accidental}</span>
              <span className="text-[24px] text-[rgba(241,236,225,0.55)]">{reading!.octave}</span>
            </span>
          </>
        ) : (
          <span className={tunerDisplayIdleClass}>{status}</span>
        )}
      </div>

      <div className="absolute left-0 right-0 bottom-36 flex items-center justify-center gap-26" aria-hidden="true">
        <span className={`${tunerArrowClass} is-flat ${pitched && cents < -IN_TUNE_CENTS ? 'is-lit' : ''}`} />
        <span
          className={`size-22 rounded-[50%] [background:radial-gradient(circle_at_40%_35%,#1d3a27,#07120b)] [box-shadow:inset_0_1px_3px_rgba(0,0,0,0.9),0_0_0_2px_#0b0c0d] [transition:background_0.1s,box-shadow_0.1s] [&.is-lit]:[background:radial-gradient(circle_at_40%_35%,#f2fff6,#4dff8e_45%,#0f8a3e)] [&.is-lit]:[box-shadow:0_0_0_2px_#0b0c0d,0_0_12px_3px_rgba(77,255,142,0.7),0_0_34px_10px_rgba(77,255,142,0.25)] ${inTune ? 'is-lit' : ''}`}
        />
        <span className={`${tunerArrowClass} is-sharp ${pitched && cents > IN_TUNE_CENTS ? 'is-lit' : ''}`} />
      </div>

      <div className="absolute left-18 right-18 bottom-10 flex justify-between items-center text-[12px] font-semibold tabular-nums text-[rgba(236,232,223,0.55)]">
        <span>{pitched ? `${cents > 0 ? '+' : cents < 0 ? '−' : ''}${Math.abs(cents).toFixed(1)} ¢` : '— ¢'}</span>
        {muted && <span className={tunerDisplayMutedClass}>Muted</span>}
        <span>{pitched && reading!.hz ? `${reading!.hz.toFixed(2)} Hz` : '— Hz'}</span>
      </div>
      <div className={tunerDisplayGlassClass} aria-hidden="true" />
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

function PitchHistory({ values }: { values: (number | null)[] }) {
  const W = 400;
  const H = 150;
  const y = (c: number) => H / 2 - (Math.max(-50, Math.min(50, c)) / 50) * (H / 2 - 4);
  const x = (i: number) => W - 34 - (values.length - 1 - i) * ((W - 34) / (HISTORY - 1));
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
      {[50, 25, 0, -25, -50].map((c) => (
        <text key={c} x={W - 4} y={Math.max(9, Math.min(H - 3, y(c) + 3))} className="strobe__axis">
          {c > 0 ? `+${c}` : c < 0 ? `−${-c}` : '0'}
        </text>
      ))}
      {runs.map((d, i) => (
        <path key={i} d={d} className="strobe__trace" />
      ))}
    </svg>
  );
}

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
