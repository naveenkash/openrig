// A unit opened for editing: large, in the middle of the stage, over the
// rack or pedalboard it came from, which stays in view but dimmed. A click
// anywhere off the unit, or Escape, closes it.
import { useEffect, useLayoutEffect, useRef, type ReactNode } from 'react';
import { createPortal } from 'react-dom';

const LARGEST = 1.9;

export function EditOverlay({ stage, label, onClose, children }: { stage: HTMLElement; label: string; onClose: () => void; children: ReactNode }) {
  const root = useRef<HTMLDivElement>(null);
  const room = useRef<HTMLDivElement>(null);
  const unit = useRef<HTMLDivElement>(null);
  // Where the press began: a knob drag that ends off the unit must not close it.
  const pressedOff = useRef(false);

  useLayoutEffect(() => {
    const fit = () => {
      const box = room.current;
      const el = unit.current;
      if (!box || !el || !el.offsetWidth || !el.offsetHeight) return;
      const scale = Math.min(box.clientWidth / el.offsetWidth, box.clientHeight / el.offsetHeight, LARGEST);
      el.style.transform = `translate(-50%, -50%) scale(${scale})`;
    };
    fit();
    const resized = new ResizeObserver(fit);
    if (room.current) resized.observe(room.current);
    if (unit.current) resized.observe(unit.current);
    return () => resized.disconnect();
  }, []);

  useEffect(() => root.current?.focus({ preventScroll: true }), []);
  useEffect(() => {
    const onKey = (e: KeyboardEvent) => {
      // A menu open over it has Escape first.
      if (e.key === 'Escape' && !document.querySelector('.menu')) onClose();
    };
    // In the capture phase, before the menu's own handler has taken the menu away.
    window.addEventListener('keydown', onKey, true);
    return () => window.removeEventListener('keydown', onKey, true);
  }, [onClose]);

  // Menus are portalled elsewhere, but their events still arrive here through React.
  const isOff = (e: React.SyntheticEvent) => e.currentTarget.contains(e.target as Node) && !(e.target as Element).closest('.edit-over__unit');

  return createPortal(
    <div
      ref={root}
      className="edit-over"
      role="dialog"
      aria-label={label}
      tabIndex={-1}
      onPointerDown={(e) => {
        pressedOff.current = isOff(e);
      }}
      onClick={(e) => {
        if (pressedOff.current && isOff(e)) onClose();
      }}
    >
      <div ref={room} className="edit-over__room">
        <div ref={unit} className="edit-over__unit">
          {children}
        </div>
      </div>
    </div>,
    stage,
  );
}
