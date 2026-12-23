// Rotary knob (F15): drag up/down, Shift (or Cmd/Ctrl) for fine adjust,
// double-click to reset, scroll wheel, arrow keys; shows the value while
// hovered or dragged. Exposed to screen readers as a slider (N10).
import { knobLabelClass } from '../ui/classes';
import { useRef, useState, type CSSProperties, type KeyboardEvent, type PointerEvent, type WheelEvent } from 'react';
import type { ParamInfo } from '../bridge/types';
import { KnobArt } from './KnobArt';
import { useMidiLearn, useParamTarget } from './MidiLearn';
import { formatValue, fromNormalised, toNormalised } from './paramMath';

export type KnobStyle = 'amp' | 'gold' | 'cream' | 'pedal' | 'chrome' | 'rack' | 'flat';

interface KnobProps {
  param: ParamInfo;
  onChange: (value: number) => void;
  onGesture?: (begin: boolean) => void;
  size?: number;
  look?: KnobStyle;
  label?: string;
  hideLabel?: boolean;
  // Print a 0-10 scale around the knob, as on amp panels.
  scale?: boolean;
  // Print a ring of dots around the knob: one for each position of a switch, eleven for a knob.
  ticks?: boolean;
}

const SWEEP = 270;

export function Knob({ param, onChange, onGesture, size = 48, look = 'amp', label, hideLabel, scale, ticks }: KnobProps) {
  const [active, setActive] = useState(false);
  const [hover, setHover] = useState(false);
  const drag = useRef<{ y: number; n: number } | null>(null);
  const learn = useMidiLearn(useParamTarget(param.id));
  const norm = toNormalised(param, param.value);
  const angle = -SWEEP / 2 + norm * SWEEP;

  const setNorm = (n: number) => {
    const v = fromNormalised(param, n);
    if (v !== param.value) onChange(v);
  };

  const onPointerDown = (e: PointerEvent<HTMLDivElement>) => {
    if (e.button !== 0) return;
    e.currentTarget.setPointerCapture(e.pointerId);
    e.currentTarget.focus();
    drag.current = { y: e.clientY, n: norm };
    setActive(true);
    onGesture?.(true);
  };
  const onPointerMove = (e: PointerEvent<HTMLDivElement>) => {
    const d = drag.current;
    if (!d) return;
    const fine = e.shiftKey || e.metaKey || e.ctrlKey;
    const pixels = fine ? 1200 : 220;
    const n = Math.min(1, Math.max(0, d.n + (d.y - e.clientY) / pixels));
    // Re-anchor so switching to fine mode mid-drag doesn't jump.
    drag.current = { y: e.clientY, n };
    setNorm(n);
  };
  const end = () => {
    if (!drag.current) return;
    drag.current = null;
    setActive(false);
    onGesture?.(false);
  };
  const onWheel = (e: WheelEvent<HTMLDivElement>) => {
    const step = e.shiftKey ? 0.002 : 0.02;
    setNorm(norm + (e.deltaY < 0 ? step : -step));
  };
  const onKeyDown = (e: KeyboardEvent<HTMLDivElement>) => {
    const step = e.shiftKey ? 0.002 : 0.01;
    const keys: Record<string, number> = {
      ArrowUp: norm + step,
      ArrowRight: norm + step,
      ArrowDown: norm - step,
      ArrowLeft: norm - step,
      PageUp: norm + 0.1,
      PageDown: norm - 0.1,
      Home: 0,
      End: 1,
    };
    if (e.key in keys) {
      e.preventDefault();
      setNorm(keys[e.key]!);
    } else if (e.key === 'Delete' || e.key === 'Backspace') {
      onChange(param.default);
    }
  };

  const text = formatValue(param, param.value);
  const name = label ?? param.name;
  return (
    <div
      className={`knob group/knob in-[.bottomBar]:flex-row in-[.bottomBar]:gap-7 in-[.bottomBar]:w-auto! in-[.metronome]:w-auto! in-[.recMetro]:w-auto! [&&]:in-[.recMaster]:w-auto! [&&&&]:in-[.recStripEq]:w-auto! [&&&]:in-[.recStripMix]:w-auto! [&&]:in-[.recStripPractice]:w-auto! knob--${look} ${active ? 'is-active' : ''} ${learn.learning ? 'is-learning' : ''}`}
      style={{ width: Math.max(size + (scale ? 22 : ticks ? 18 : 0), 44), '--angle': `${angle}deg` } as CSSProperties}
    >
      <div
        className="knob__dial group-[.is-learning]/knob:after:content-[''] group-[.is-learning]/knob:after:absolute group-[.is-learning]/knob:after:-inset-7 group-[.is-learning]/knob:after:z-5 group-[.is-learning]/knob:after:rounded-[50%] group-[.is-learning]/knob:after:pointer-events-none group-[.is-learning]/knob:after:[border:2px_solid_rgba(247,210,122,0.95)] group-[.is-learning]/knob:after:[animation:learn-ring_1.1s_ease-in-out_infinite] motion-reduce:group-[.is-learning]/knob:after:[animation:none]"
        role="slider"
        tabIndex={0}
        aria-label={name}
        aria-valuemin={param.min}
        aria-valuemax={param.max}
        aria-valuenow={param.value}
        aria-valuetext={text}
        style={{ width: size, height: size }}
        onPointerDown={onPointerDown}
        onPointerMove={onPointerMove}
        onPointerUp={end}
        onPointerCancel={end}
        onLostPointerCapture={end}
        onDoubleClick={() => onChange(param.default)}
        onWheel={onWheel}
        onKeyDown={onKeyDown}
        onContextMenu={learn.onContextMenu}
        onMouseEnter={() => setHover(true)}
        onMouseLeave={() => setHover(false)}
      >
        {scale && <KnobScale size={size} />}
        {ticks && !scale && <KnobTicks size={size} count={param.kind === 'choice' ? (param.choices?.length ?? 2) : 11} />}
        {look === 'flat' ? (
          <svg viewBox="0 0 100 100" width={size} height={size} aria-hidden="true">
            <FlatKnob angle={angle} norm={norm} />
          </svg>
        ) : (
          <KnobArt look={look} norm={norm} angle={angle} />
        )}
        {(hover || active) && <div className="knob__value">{text}</div>}
      </div>
      {!hideLabel && <div className={`knob__label snug-bar:in-[.bottomBar.is-recorder]:hidden ${knobLabelClass}`}>{name}</div>}
      {learn.menu}
    </div>
  );
}

// The scale printed around an amp knob: a line for each of 0 to 10, the even ones numbered.
function KnobScale({ size }: { size: number }) {
  const box = size + 34;
  return (
    <svg className="knob__scale" width={box} height={box} viewBox={`${-box / 2} ${-box / 2} ${box} ${box}`} aria-hidden="true">
      {Array.from({ length: 11 }, (_, i) => {
        const a = ((-SWEEP / 2 + (i * SWEEP) / 10 - 90) * Math.PI) / 180;
        const at = (r: number) => ({ x: (size / 2 + r) * Math.cos(a), y: (size / 2 + r) * Math.sin(a) });
        const [from, to, number] = [at(1.5), at(i % 2 ? 7 : 4), at(11)];
        return (
          <g key={i}>
            <line x1={from.x} y1={from.y} x2={to.x} y2={to.y} />
            {i % 2 === 0 && (
              <text {...number} textAnchor="middle" dominantBaseline="central">
                {i}
              </text>
            )}
          </g>
        );
      })}
    </svg>
  );
}

// Dots around a knob, from its lowest position to its highest; the two ends are larger.
function KnobTicks({ size, count }: { size: number; count: number }) {
  const r = size / 2 + 6.5;
  const box = size + 22;
  return (
    <svg className="knob__scale knob__ticks" width={box} height={box} viewBox={`${-box / 2} ${-box / 2} ${box} ${box}`} aria-hidden="true">
      {Array.from({ length: count }, (_, i) => {
        const a = ((-SWEEP / 2 + (i * SWEEP) / Math.max(1, count - 1) - 90) * Math.PI) / 180;
        return <circle key={i} cx={r * Math.cos(a)} cy={r * Math.sin(a)} r={i === 0 || i === count - 1 ? 1.7 : 1.05} />;
      })}
    </svg>
  );
}

// A software-style knob with a value arc (used on utility panels).
function FlatKnob({ angle, norm }: { angle: number; norm: number }) {
  const r = 40;
  const arc = (a: number) => {
    const rad = ((a - 90) * Math.PI) / 180;
    return [50 + r * Math.cos(rad), 50 + r * Math.sin(rad)] as const;
  };
  const [sx, sy] = arc(-SWEEP / 2);
  const [ex, ey] = arc(angle);
  const large = norm * SWEEP > 180 ? 1 : 0;
  return (
    <>
      <circle cx="50" cy="50" r={r} className="knob-flat__track" />
      {norm > 0.001 && <path d={`M ${sx} ${sy} A ${r} ${r} 0 ${large} 1 ${ex} ${ey}`} className="knob-flat__fill" />}
      <circle cx="50" cy="50" r="29" className="knob-flat__cap" />
      <line x1="50" y1="50" x2="50" y2="27" className="knob-flat__pointer" transform={`rotate(${angle} 50 50)`} />
    </>
  );
}
