// A number in a dark window: drag it up or down (Shift for fine steps), scroll
// it, use the arrow keys, or double-click to type.
import { tempoValueClass } from '../ui/classes';
import { useRef, useState } from 'react';

interface DragValueProps {
  label: string;
  value: number;
  min: number;
  max: number;
  step: number;
  fineStep: number;
  perPixel: number; // how far one pixel of a drag goes
  format: (value: number) => string;
  onChange: (value: number) => void;
  title?: string;
  className?: string;
}

export function DragValue({ label, value, min, max, step, fineStep, perPixel, format, onChange, title, className = '' }: DragValueProps) {
  const [editing, setEditing] = useState<string | null>(null);
  const drag = useRef<{ y: number; value: number } | null>(null);
  const set = (next: number) => onChange(Math.min(max, Math.max(min, Math.round(next / fineStep) * fineStep)));
  const commit = () => {
    if (editing !== null && editing.trim() !== '' && Number.isFinite(Number(editing))) set(Number(editing));
    setEditing(null);
  };
  if (editing !== null)
    return (
      <input
        className={`${tempoValueClass} w-58 text-center cursor-text [outline:none] ${className}`}
        aria-label={label}
        autoFocus
        value={editing}
        onChange={(e) => setEditing(e.target.value.replace(/[^0-9.-]/g, ''))}
        onBlur={commit}
        onKeyDown={(e) => {
          if (e.key === 'Enter') commit();
          if (e.key === 'Escape') setEditing(null);
        }}
      />
    );
  return (
    <span
      className={`${tempoValueClass} ${className}`}
      title={title}
      role="spinbutton"
      tabIndex={0}
      aria-label={label}
      aria-valuenow={value}
      aria-valuemin={min}
      aria-valuemax={max}
      onDoubleClick={() => setEditing(format(value))}
      onPointerDown={(e) => {
        e.currentTarget.setPointerCapture(e.pointerId);
        drag.current = { y: e.clientY, value };
      }}
      onPointerMove={(e) => {
        if (!drag.current) return;
        set(drag.current.value + (drag.current.y - e.clientY) * (e.shiftKey ? fineStep : perPixel));
      }}
      onPointerUp={() => (drag.current = null)}
      onWheel={(e) => set(value + (e.deltaY < 0 ? 1 : -1) * (e.shiftKey ? fineStep : step))}
      onKeyDown={(e) => {
        if (e.key === 'ArrowUp') set(value + (e.shiftKey ? fineStep : step));
        else if (e.key === 'ArrowDown') set(value - (e.shiftKey ? fineStep : step));
        else if (e.key === 'Enter') setEditing(format(value));
        else return;
        e.preventDefault();
        e.stopPropagation();
      }}
    >
      {format(value)}
    </span>
  );
}
