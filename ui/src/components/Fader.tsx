// A console fader: drag the cap (Shift or Cmd/Ctrl for fine), click the
// track to jump, scroll, arrow keys, double-click to reset. A slider to
// screen readers, like the knobs.
import { useMidiLearn, useParamTarget } from './MidiLearn';
import { useRef, useState, type KeyboardEvent, type PointerEvent, type WheelEvent } from 'react';
import type { ParamInfo } from '../bridge/types';
import { formatValue, fromNormalised, toNormalised } from './paramMath';

interface FaderProps {
  param: ParamInfo;
  onChange: (value: number) => void;
  onGesture?: (begin: boolean) => void;
  label: string;
  height?: number;
  // Scale marks, in the parameter's units.
  marks?: number[];
  // No scale at all (a graphic EQ's sliders).
  bare?: boolean;
}

export const FADER_CAP = 34; // the cap's height; it travels the track minus this
const CAP = FADER_CAP;

export function Fader({ param, onChange, onGesture, label, height = 196, marks = [12, 6, 0, -6, -12, -24, -40], bare }: FaderProps) {
  const cap = bare ? 18 : CAP;
  const track = useRef<HTMLDivElement>(null);
  const drag = useRef<{ y: number; n: number } | null>(null);
  const [active, setActive] = useState(false);
  const learn = useMidiLearn(useParamTarget(param.id));
  const norm = toNormalised(param, param.value);
  const travel = height - cap;

  const setNorm = (n: number) => {
    const v = fromNormalised(param, Math.min(1, Math.max(0, n)));
    if (v !== param.value) onChange(v);
  };

  const onPointerDown = (e: PointerEvent<HTMLDivElement>) => {
    if (e.button !== 0) return;
    e.currentTarget.setPointerCapture(e.pointerId);
    e.currentTarget.focus();
    const rect = track.current!.getBoundingClientRect();
    const scale = rect.height / height; // the stage may be scaled
    const onCap = (e.target as HTMLElement).closest('.fader__cap');
    let n = norm;
    if (!onCap) {
      // A click on the track brings the cap's centre there.
      n = 1 - ((e.clientY - rect.top) / scale - cap / 2) / travel;
      setNorm(n);
    }
    drag.current = { y: e.clientY, n: Math.min(1, Math.max(0, n)) };
    setActive(true);
    onGesture?.(true);
  };
  const onPointerMove = (e: PointerEvent<HTMLDivElement>) => {
    const d = drag.current;
    if (!d) return;
    const rect = track.current!.getBoundingClientRect();
    const scale = rect.height / height;
    const fine = e.shiftKey || e.metaKey || e.ctrlKey ? 0.2 : 1;
    const n = Math.min(1, Math.max(0, d.n + ((d.y - e.clientY) / scale / travel) * fine));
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
    setNorm(norm + (e.deltaY < 0 ? 1 : -1) * (e.shiftKey ? 0.005 : 0.02));
  };
  const onKeyDown = (e: KeyboardEvent<HTMLDivElement>) => {
    const step = e.shiftKey ? 0.005 : 0.02;
    if (e.key === 'ArrowUp' || e.key === 'ArrowRight') setNorm(norm + step);
    else if (e.key === 'ArrowDown' || e.key === 'ArrowLeft') setNorm(norm - step);
    else if (e.key === 'Home') setNorm(0);
    else if (e.key === 'End') setNorm(1);
    else return;
    e.preventDefault();
  };

  const capTop = (1 - norm) * travel;
  const text = param.value <= param.min ? '−∞ dB' : formatValue(param, param.value);
  return (
    <div className={`fader${bare ? ' fader--bare' : ''}${learn.learning ? ' is-learning' : ''}`} style={{ height }} onContextMenu={learn.onContextMenu}>
      {learn.menu}
      {!bare && (
        <div className="fader__scale" aria-hidden="true">
          {marks.map((m) => (
            <span key={m} className={`fader__mark${m === 0 ? ' is-unity' : ''}`} style={{ top: cap / 2 + (1 - toNormalised(param, m)) * travel }}>
              {m > 0 ? `+${m}` : m}
            </span>
          ))}
          <span className="fader__mark" style={{ top: cap / 2 + travel }}>
            ∞
          </span>
        </div>
      )}
      <div
        ref={track}
        className={`fader__track${active ? ' is-active' : ''}`}
        role="slider"
        tabIndex={0}
        aria-label={label}
        aria-valuemin={param.min}
        aria-valuemax={param.max}
        aria-valuenow={param.value}
        aria-valuetext={text}
        onPointerDown={onPointerDown}
        onPointerMove={onPointerMove}
        onPointerUp={end}
        onPointerCancel={end}
        onLostPointerCapture={end}
        onDoubleClick={() => onChange(param.default)}
        onWheel={onWheel}
        onKeyDown={onKeyDown}
        title={`${label}: ${text}`}
      >
        <div className="fader__slot" />
        <div className="fader__cap" style={{ top: capTop, height: cap }}>
          <span className="fader__line" />
        </div>
      </div>
    </div>
  );
}
