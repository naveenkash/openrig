// A console fader: drag the cap (Shift or Cmd/Ctrl for fine), click the
// track to jump, scroll, arrow keys, double-click to reset. A slider to
// screen readers, like the knobs.
import { faderMarkClass } from '../ui/classes';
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
  // Lying on its side, low on the left, with no scale (a graphic EQ's sliders). `height` is then its length.
  horizontal?: boolean;
}

export const FADER_CAP = 34; // the cap's height; it travels the track minus this
const CAP = FADER_CAP;

export function Fader({ param, onChange, onGesture, label, height = 196, marks = [12, 6, 0, -6, -12, -24, -40], horizontal }: FaderProps) {
  const cap = horizontal ? 14 : CAP;
  const track = useRef<HTMLDivElement>(null);
  const drag = useRef<{ at: number; n: number } | null>(null);
  const [active, setActive] = useState(false);
  const learn = useMidiLearn(useParamTarget(param.id));
  const norm = toNormalised(param, param.value);
  const travel = height - cap;
  // Everything below works along the fader: how far the pointer is up it (or along it), and what one of its pixels
  // measures on the screen (the stage may be scaled).
  const along = (e: PointerEvent<HTMLDivElement>) => (horizontal ? e.clientX : -e.clientY);
  const scaleOf = (rect: DOMRect) => (horizontal ? rect.width : rect.height) / height;

  const setNorm = (n: number) => {
    const v = fromNormalised(param, Math.min(1, Math.max(0, n)));
    if (v !== param.value) onChange(v);
  };

  const onPointerDown = (e: PointerEvent<HTMLDivElement>) => {
    if (e.button !== 0) return;
    e.currentTarget.setPointerCapture(e.pointerId);
    e.currentTarget.focus();
    const rect = track.current!.getBoundingClientRect();
    const onCap = (e.target as HTMLElement).closest('.fader__cap');
    let n = norm;
    if (!onCap) {
      // A click on the track brings the cap's centre there.
      n = ((along(e) - (horizontal ? rect.left : -rect.bottom)) / scaleOf(rect) - cap / 2) / travel;
      setNorm(n);
    }
    drag.current = { at: along(e), n: Math.min(1, Math.max(0, n)) };
    setActive(true);
    onGesture?.(true);
  };
  const onPointerMove = (e: PointerEvent<HTMLDivElement>) => {
    const d = drag.current;
    if (!d) return;
    const rect = track.current!.getBoundingClientRect();
    const fine = e.shiftKey || e.metaKey || e.ctrlKey ? 0.2 : 1;
    const n = Math.min(1, Math.max(0, d.n + ((along(e) - d.at) / scaleOf(rect) / travel) * fine));
    drag.current = { at: along(e), n };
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

  // The bottom of a mixer fader is silence; the end of an EQ slider is just its largest cut.
  const text = !horizontal && param.value <= param.min ? '−∞ dB' : formatValue(param, param.value);
  return (
    <div
      className={`group/fader [.strip>&]:mt-auto flex gap-6 ${horizontal ? 'fader--horizontal is-horizontal' : ''} ${learn.learning ? 'is-learning' : ''}`}
      style={horizontal ? { width: height } : { height }}
      onContextMenu={learn.onContextMenu}
    >
      {learn.menu}
      {!horizontal && (
        <div className="relative w-22 in-[.loopTrackFader]:hidden in-[.recStripMix]:hidden" aria-hidden="true">
          {marks.map((m) => (
            <span key={m} className={`${faderMarkClass} ${m === 0 ? 'is-unity' : ''}`} style={{ top: cap / 2 + (1 - toNormalised(param, m)) * travel }}>
              {m > 0 ? `+${m}` : m}
            </span>
          ))}
          <span className={faderMarkClass} style={{ top: cap / 2 + travel }}>
            ∞
          </span>
        </div>
      )}
      <div
        ref={track}
        className={`fader__track group/faderTrack relative w-30 cursor-ns-resize [touch-action:none] rounded-[4px] focus-visible:[outline-offset:4px] group-[.is-learning]/fader:after:content-[''] group-[.is-learning]/fader:after:absolute group-[.is-learning]/fader:after:-inset-7 group-[.is-learning]/fader:after:z-5 group-[.is-learning]/fader:after:rounded-[50%] group-[.is-learning]/fader:after:pointer-events-none group-[.is-learning]/fader:after:[border:2px_solid_rgba(247,210,122,0.95)] group-[.is-learning]/fader:after:[animation:learn-ring_1.1s_ease-in-out_infinite] [&&]:group-[.is-learning]/fader:after:-inset-4 [&&]:group-[.is-learning]/fader:after:rounded-[8px] motion-reduce:group-[.is-learning]/fader:after:[animation:none] ${active ? 'is-active' : ''}`}
        role="slider"
        tabIndex={0}
        aria-orientation={horizontal ? 'horizontal' : 'vertical'}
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
        <div className="fader__slot absolute left-[50%] top-10 bottom-10 w-6 -ml-3 rounded-[3px] bg-[#050506] [box-shadow:inset_0_1px_3px_rgba(0,0,0,0.9),0_1px_0_rgba(255,255,255,0.07)]" />
        <div
          className="fader__cap group-[.is-muted]/strip:[filter:brightness(0.7)] absolute left-0 w-30 h-34 rounded-[4px] [background:repeating-linear-gradient(rgba(0,0,0,0.32)_0_1px,transparent_1px_4px),linear-gradient(#eceef1,#a8adb4_45%,#6c7178_55%,#c2c6cb)] [box-shadow:0_6px_8px_rgba(0,0,0,0.65),0_2px_2px_rgba(0,0,0,0.6),inset_0_1px_0_rgba(255,255,255,0.85),0_0_0_1px_#111] [transition:box-shadow_0.15s] group-[.is-active]/faderTrack:[box-shadow:0_8px_10px_rgba(0,0,0,0.7),0_2px_2px_rgba(0,0,0,0.6),inset_0_1px_0_rgba(255,255,255,0.85),0_0_0_1px_#111,0_0_10px_rgba(242,193,78,0.35)] group-hover/faderTrack:[box-shadow:0_8px_10px_rgba(0,0,0,0.7),0_2px_2px_rgba(0,0,0,0.6),inset_0_1px_0_rgba(255,255,255,0.85),0_0_0_1px_#111,0_0_10px_rgba(242,193,78,0.35)]"
          style={horizontal ? { left: norm * travel, width: cap } : { top: (1 - norm) * travel, height: cap }}
        >
          <span className="fader__line absolute left-3 right-3 top-[50%] h-2 -mt-1 bg-white [box-shadow:0_0_0_1px_rgba(0,0,0,0.45)] group-[.is-di]/strip:[background:#bfe0ff]" />
        </div>
      </div>
    </div>
  );
}
