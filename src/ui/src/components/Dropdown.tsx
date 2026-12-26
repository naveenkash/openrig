// OpenRig's own drop-down list, used wherever one value is picked from several.
// The system's <select> opens a list drawn by the operating system, which
// looks nothing like the rest of the app, so nothing here uses it.
//
// It is written like a <select>: <option> and <optgroup> children, a value,
// and an onChange that receives { target: { value } } (always a string).
import { menuClass, menuHeadingClass, menuItemClass } from '../ui/classes';
import { Children, isValidElement, useEffect, useLayoutEffect, useMemo, useRef, useState, type ReactElement, type ReactNode } from 'react';
import { createPortal } from 'react-dom';

interface Choice {
  value: string;
  label: ReactNode;
  disabled: boolean;
  group?: string;
}

interface DropdownProps {
  value: string | number;
  onChange: (event: { target: { value: string } }) => void;
  children: ReactNode;
  className?: string;
  disabled?: boolean;
  title?: string;
  'aria-label'?: string;
}

function choicesOf(children: ReactNode, group?: string): Choice[] {
  const out: Choice[] = [];
  Children.forEach(children, (child) => {
    if (!isValidElement(child)) return;
    const el = child as ReactElement<{ value?: string | number; disabled?: boolean; label?: string; children?: ReactNode }>;
    if (el.type === 'optgroup') out.push(...choicesOf(el.props.children, el.props.label));
    else if (el.type === 'option') out.push({ value: String(el.props.value ?? ''), label: el.props.children, disabled: !!el.props.disabled, group });
    else out.push(...choicesOf(el.props.children, group)); // a fragment
  });
  return out;
}

export function Dropdown({ value, onChange, children, className, disabled, title, 'aria-label': ariaLabel }: DropdownProps) {
  const choices = useMemo(() => choicesOf(children), [children]);
  const current = choices.find((c) => c.value === String(value));
  const [open, setOpen] = useState(false);
  const [active, setActive] = useState(-1);
  const [place, setPlace] = useState<{ left: number; top?: number; bottom?: number; width: number; maxHeight: number }>({
    left: 0,
    top: 0,
    width: 0,
    maxHeight: 300,
  });
  const button = useRef<HTMLButtonElement>(null);
  const list = useRef<HTMLDivElement>(null);

  const show = () => {
    if (disabled) return;
    setActive(choices.findIndex((c) => c.value === String(value)));
    setOpen(true);
  };
  const pick = (c: Choice) => {
    if (c.disabled) return;
    setOpen(false);
    button.current?.focus();
    if (c.value !== String(value)) onChange({ target: { value: c.value } });
  };
  const move = (step: number) => {
    if (!choices.some((c) => !c.disabled)) return;
    let i = active;
    do i = (i + step + choices.length) % choices.length;
    while (choices[i]!.disabled);
    setActive(i);
  };

  // Under the button, or over it when there is more room above. Never off the window.
  useLayoutEffect(() => {
    if (!open || !button.current) return;
    const r = button.current.getBoundingClientRect();
    const below = window.innerHeight - r.bottom - 10;
    const above = r.top - 10;
    const up = below < 180 && above > below;
    const width = Math.max(r.width, 150);
    const left = Math.max(6, Math.min(r.left, window.innerWidth - width - 6));
    setPlace(up ? { left, bottom: window.innerHeight - r.top + 4, width, maxHeight: above } : { left, top: r.bottom + 4, width, maxHeight: below });
  }, [open]);

  useEffect(() => {
    if (!open) return;
    const away = (e: Event) => {
      const t = e.target as Node;
      if (!list.current?.contains(t) && !button.current?.contains(t)) setOpen(false);
    };
    const close = () => setOpen(false);
    window.addEventListener('pointerdown', away, true);
    window.addEventListener('resize', close);
    window.addEventListener('blur', close);
    return () => {
      window.removeEventListener('pointerdown', away, true);
      window.removeEventListener('resize', close);
      window.removeEventListener('blur', close);
    };
  }, [open]);

  // Keep the row the keyboard is on in view.
  useEffect(() => {
    if (open) list.current?.querySelector('.is-active')?.scrollIntoView({ block: 'nearest' });
  }, [open, active]);

  const onKeyDown = (e: React.KeyboardEvent) => {
    if (!open) {
      if (e.key === 'ArrowDown' || e.key === 'ArrowUp' || e.key === 'Enter' || e.key === ' ') {
        e.preventDefault();
        show();
      }
      return;
    }
    if (e.key === 'ArrowDown' || e.key === 'ArrowUp') {
      e.preventDefault();
      move(e.key === 'ArrowDown' ? 1 : -1);
    } else if (e.key === 'Enter' || e.key === ' ') {
      e.preventDefault();
      if (choices[active]) pick(choices[active]!);
    } else if (e.key === 'Escape' || e.key === 'Tab') {
      if (e.key === 'Escape') e.stopPropagation();
      setOpen(false);
    }
  };

  return (
    <>
      <button
        ref={button}
        type="button"
        role="combobox"
        aria-haspopup="listbox"
        aria-expanded={open}
        aria-label={ariaLabel}
        title={title}
        disabled={disabled}
        className={`select group/select flex items-center justify-between gap-8 text-left cursor-pointer min-w-0 disabled:cursor-default disabled:opacity-50 [&.is-open]:border-[#5a4511] [&.is-open]:[box-shadow:var(--recess),0_0_0_2px_rgba(242,193,78,0.25)] in-[.audioPick]:w-full in-[.audioPick]:text-ellipsis ${className ? `${className}` : ''} ${open ? 'is-open' : ''}`}
        data-value={String(value)}
        onClick={(e) => {
          // Inside a <label>, a click on the label's text arrives as a second click here.
          e.preventDefault();
          if (open) setOpen(false);
          else show();
        }}
        onKeyDown={onKeyDown}
      >
        <span className="truncate flex-1 min-w-0 in-[.tunerLcd]:text-center">{current ? current.label : '—'}</span>
        <svg
          className="flex-none text-muted [transition:transform_0.12s] group-[.is-open]/select:[transform:rotate(180deg)] [&&]:in-[.gearHeaderSelect]:hidden [&&]:in-[.cabSelect]:hidden in-[.tunerLcd]:hidden"
          viewBox="0 0 10 6"
          width="9"
          height="6"
          aria-hidden="true"
        >
          <path d="M1 1l4 4 4-4" fill="none" stroke="currentColor" strokeWidth="1.6" strokeLinecap="round" strokeLinejoin="round" />
        </svg>
      </button>
      {open &&
        createPortal(
          <div
            ref={list}
            className={`menu ${menuClass} selectMenu [&&]:z-210 overflow-y-auto [&_[role='presentation']+[role='presentation']]:mt-3`}
            role="listbox"
            aria-label={ariaLabel}
            style={{ left: place.left, top: place.top, bottom: place.bottom, minWidth: place.width, maxHeight: place.maxHeight }}
          >
            {choices.map((c, i) => (
              <div key={`${c.group ?? ''}/${c.value}`} role="presentation">
                {c.group && c.group !== choices[i - 1]?.group && <div className={menuHeadingClass}>{c.group}</div>}
                <button
                  type="button"
                  role="option"
                  aria-selected={c.value === String(value)}
                  disabled={c.disabled}
                  tabIndex={-1}
                  className={`${menuItemClass} ${c.value === String(value) ? 'is-current' : ''} ${i === active ? 'is-active' : ''}`}
                  onPointerEnter={() => setActive(i)}
                  onClick={() => pick(c)}
                >
                  {c.label}
                </button>
              </div>
            ))}
          </div>,
          document.body,
        )}
    </>
  );
}
