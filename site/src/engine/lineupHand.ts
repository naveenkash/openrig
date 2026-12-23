// The hand on all the gear: scrolling and dragging move the stage, and the line-up feels the pointer over it.
import { clamp } from './math';

interface Reins {
  box: HTMLElement;
  stage: HTMLElement;
  line: HTMLElement;
  signal: AbortSignal;
  goal(): number;
  /** How far apart two pieces on the stage are, in px. */
  apart(): number;
  aim(to: number): void;
  /** The push is over: come to rest on a piece. */
  rest(): void;
  go(to: number): void;
  /** To the piece this share of the way along the line-up. */
  sweep(share: number): void;
  feel(share: number | null): void;
  point(x: number, y: number): void;
}

export function listen({ box, stage, line, signal, goal, apart, aim, rest, go, sweep, feel, point }: Reins) {
  let settle = 0,
    drag: { x: number; from: number; far: number } | null = null;
  const hear = <K extends keyof HTMLElementEventMap>(el: HTMLElement, name: K, run: (e: HTMLElementEventMap[K]) => void) =>
    el.addEventListener(name, run, { signal, passive: false });
  signal.addEventListener('abort', () => clearTimeout(settle));
  hear(box, 'pointermove', (e) => e.pointerType === 'mouse' && point(e.clientX, e.clientY));
  hear(box, 'wheel', (e) => {
    if (e.ctrlKey) return;
    e.preventDefault();
    const by = Math.abs(e.deltaX) > Math.abs(e.deltaY) ? e.deltaX : e.deltaY;
    aim(goal() + (by * (e.deltaMode ? 30 : 1)) / 240);
    clearTimeout(settle);
    settle = window.setTimeout(rest, 130);
  });
  hear(stage, 'pointerdown', (e) => {
    if (e.button) return;
    drag = { x: e.clientX, from: goal(), far: 0 };
    stage.setPointerCapture(e.pointerId);
  });
  hear(stage, 'pointermove', (e) => {
    if (!drag) return;
    drag.far = Math.max(drag.far, Math.abs(e.clientX - drag.x));
    aim(drag.from - (e.clientX - drag.x) / apart());
  });
  const drop = (e: PointerEvent) => {
    if (!drag) return;
    const pressed = drag.far < 6 && e.type === 'pointerup';
    drag = null;
    if (!pressed) return rest();
    const slot = document.elementsFromPoint(e.clientX, e.clientY).flatMap((el) => el.closest<HTMLElement>('[data-slot]') ?? [])[0];
    if (slot) go(Number(slot.dataset.slot)); // one of the neighbours
  };
  hear(stage, 'pointerup', drop);
  hear(stage, 'pointercancel', drop);
  // Held down on the line-up, the stage follows the hand along it.
  const sweeping = (e: PointerEvent) => {
    const { left, width } = line.getBoundingClientRect(),
      share = clamp((e.clientX - left) / width);
    feel(share);
    if (e.buttons) sweep(share);
  };
  hear(line, 'pointermove', sweeping);
  hear(line, 'pointerdown', (e) => {
    if (e.pointerType !== 'mouse') sweeping(e);
  });
  hear(line, 'pointerleave', () => feel(null));
  hear(line, 'pointercancel', () => feel(null));
}
