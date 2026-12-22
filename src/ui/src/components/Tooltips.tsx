// One tooltip for the whole window. Any element with a `title`, and any
// icon-only button with an `aria-label`, gets it: shown after a short rest of
// the pointer (or on keyboard focus), below the control, flipped above when
// there's no room. The native `title` is taken off the element as it's read,
// so the system's own tooltip never doubles up with this one.
import { useEffect, useLayoutEffect, useRef, useState } from 'react';

interface Tip {
  text: string;
  x: number;
  top: number;
  bottom: number;
}

const DELAY_MS = 450;

function tipFor(el: HTMLElement): string {
  const title = el.getAttribute('title');
  if (title) {
    el.dataset.tip = title;
    el.removeAttribute('title');
    // The title was also the control's name for screen readers.
    if (!el.getAttribute('aria-label') && !el.textContent?.trim()) el.setAttribute('aria-label', title);
  }
  const shown = el.textContent?.trim() ?? '';
  const text = el.dataset.tip || (el.tagName === 'BUTTON' && el.getAttribute('role') !== 'switch' && !shown ? el.getAttribute('aria-label') : '') || '';
  return text === shown ? '' : text;
}

function find(target: EventTarget | null): { el: HTMLElement; text: string } | null {
  let el = target instanceof Element ? (target.closest('[title], [data-tip], button[aria-label]') as HTMLElement | null) : null;
  while (el) {
    const text = tipFor(el);
    if (text) return { el, text };
    el = el.parentElement?.closest('[title], [data-tip], button[aria-label]') as HTMLElement | null;
  }
  return null;
}

export function Tooltips() {
  const [tip, setTip] = useState<Tip | null>(null);
  const [place, setPlace] = useState<{ left: number; top: number } | null>(null);
  const box = useRef<HTMLDivElement>(null);

  useEffect(() => {
    let timer = 0;
    let over: HTMLElement | null = null;
    const hide = () => {
      window.clearTimeout(timer);
      over = null;
      setTip(null);
    };
    const show = (el: HTMLElement, text: string, delay: number) => {
      window.clearTimeout(timer);
      over = el;
      timer = window.setTimeout(() => {
        if (!el.isConnected) return;
        const r = el.getBoundingClientRect();
        setTip({ text, x: r.left + r.width / 2, top: r.top, bottom: r.bottom });
      }, delay);
    };
    const onOver = (e: PointerEvent) => {
      if (e.pointerType === 'touch' || e.buttons !== 0) return;
      const hit = find(e.target);
      if (!hit) return hide();
      if (hit.el !== over) {
        setTip(null);
        show(hit.el, hit.text, DELAY_MS);
      }
    };
    const onFocus = (e: FocusEvent) => {
      const hit = e.target instanceof HTMLElement && e.target.matches(':focus-visible') ? find(e.target) : null;
      if (hit && hit.el === e.target) show(hit.el, hit.text, DELAY_MS);
    };
    document.addEventListener('pointerover', onOver);
    document.addEventListener('pointerdown', hide, true);
    document.addEventListener('keydown', hide, true);
    document.addEventListener('wheel', hide, { capture: true, passive: true });
    document.addEventListener('focusin', onFocus);
    document.addEventListener('focusout', hide);
    document.documentElement.addEventListener('pointerleave', hide);
    window.addEventListener('blur', hide);
    return () => {
      window.clearTimeout(timer);
      document.removeEventListener('pointerover', onOver);
      document.removeEventListener('pointerdown', hide, true);
      document.removeEventListener('keydown', hide, true);
      document.removeEventListener('wheel', hide, { capture: true });
      document.removeEventListener('focusin', onFocus);
      document.removeEventListener('focusout', hide);
      document.documentElement.removeEventListener('pointerleave', hide);
      window.removeEventListener('blur', hide);
    };
  }, []);

  // Measured once it's in the page: centred on the control, kept on screen.
  useLayoutEffect(() => {
    const el = box.current;
    if (!tip || !el) return setPlace(null);
    const { width, height } = el.getBoundingClientRect();
    const gap = 8;
    const edge = 6;
    const left = Math.max(edge, Math.min(tip.x - width / 2, window.innerWidth - width - edge));
    const below = tip.bottom + gap + height <= window.innerHeight - edge;
    setPlace({ left, top: below ? tip.bottom + gap : Math.max(edge, tip.top - gap - height) });
  }, [tip]);

  if (!tip) return null;
  return (
    <div
      ref={box}
      className={`fixed z-10000 pointer-events-none max-w-280 px-9 pt-5 pb-6 rounded-[6px] text-[12px] leading-[1.35] font-medium text-[#f1eee6] w-[max-content] bg-[rgba(14,15,18,0.97)] [border:1px_solid_rgba(255,255,255,0.14)] [box-shadow:0_8px_22px_rgba(0,0,0,0.6),0_1px_0_rgba(255,255,255,0.05)_inset] opacity-0 [transform:translateY(2px)] [&.is-shown]:opacity-100 [&.is-shown]:[transform:none] [&.is-shown]:[transition:opacity_0.12s,transform_0.12s_var(--ease-out)] motion-reduce:[&.is-shown]:[transition:none] ${place ? 'is-shown' : ''}`}
      role="tooltip"
      style={place ?? { left: 0, top: 0 }}
    >
      {tip.text}
    </div>
  );
}
