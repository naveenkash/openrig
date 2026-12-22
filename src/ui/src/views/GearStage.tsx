// The stage gear stands on: how a pedal, a rack or a pedalboard is scaled and
// placed to fill it.
import { createContext, useCallback, useLayoutEffect, useRef, useState, type ReactNode } from 'react';

// How the stage's content is placed: its scale, and how far its base is
// from the bottom of the stage.
interface Placement {
  scale: number;
  bottom: string;
  scene: 'room' | 'rack' | 'board';
}

const FLOOR = 0.11;

// Gear stands on the floor: its base sits FLOOR of the way up from the
// bottom, and it scales to fit the space above that.
function standOnFloor(stage: HTMLElement, content: HTMLElement): Placement | null {
  const w = content.scrollWidth;
  const h = content.scrollHeight;
  if (!w || !h) return null;
  const scale = Math.min((stage.clientWidth - 40) / w, (stage.clientHeight * (1 - FLOOR) - 28) / h, 1.6);
  return { scale: Math.max(0.4, scale), bottom: `${FLOOR * 100}%`, scene: 'room' };
}

// A module rack takes the whole stage, edge to edge, with no room behind
// it. It is scaled to the stage's height, then widened by as many of its
// spare blank panels as it takes to reach both sides.
function fillWithRack(stage: HTMLElement, rack: HTMLElement): Placement | null {
  const spare = rack.querySelector<HTMLElement>('.module-slot--spare');
  const height = rack.offsetHeight;
  if (!spare || !height) return null;
  const fitted = spare.offsetLeft; // the rack's own end plate and slots
  const byHeight = stage.clientHeight / height;
  const spares = Math.max(0, Math.ceil((stage.clientWidth / byHeight - fitted) / spare.offsetWidth));
  const width = fitted + spares * spare.offsetWidth;
  rack.style.width = `${width}px`;
  const scale = stage.clientWidth / width;
  return { scale, bottom: `${(stage.clientHeight - height * scale) / 2}px`, scene: 'rack' };
}

// Pedals stand on the floor, seen from above, and the floor is the whole
// stage: the board is scaled to fit its row of pedals and stretched to the
// stage's edges, so gear can be dropped anywhere on it.
function fillWithBoard(stage: HTMLElement, board: HTMLElement): Placement | null {
  const row = board.querySelector<HTMLElement>('.pedalboard__row');
  if (!row?.offsetWidth || !row.offsetHeight) return null;
  const scale = Math.min(stage.clientWidth / row.offsetWidth, stage.clientHeight / row.offsetHeight, 1.6);
  board.style.width = `${stage.clientWidth / scale}px`;
  board.style.height = `${stage.clientHeight / scale}px`;
  return { scale, bottom: '0px', scene: 'board' };
}

// The stage's own element, for what is drawn over the whole of it.
export const StageContext = createContext<HTMLElement | null>(null);

// Scales its content to fit, so faceplates keep their proportions in any
// window size. The placement is written straight to the elements: it is
// measured from them, and a rack's width has to change in the same step
// as its scale.
export function Stage({ children }: { children: ReactNode }) {
  const outer = useRef<HTMLDivElement>(null);
  const [element, setElement] = useState<HTMLElement | null>(null);
  useLayoutEffect(() => setElement(outer.current), []);
  const inner = useRef<HTMLDivElement>(null);
  const fit = useCallback(() => {
    const stage = outer.current;
    const content = inner.current;
    if (!stage || !content) return;
    const rack = content.querySelector<HTMLElement>('.lunchbox--fill');
    const board = content.querySelector<HTMLElement>('.pedalboard');
    const placed = rack ? fillWithRack(stage, rack) : board ? fillWithBoard(stage, board) : standOnFloor(stage, content);
    if (!placed) return;
    stage.dataset.scene = placed.scene;
    content.style.bottom = placed.bottom;
    content.style.transform = `translateX(-50%) scale(${placed.scale})`;
  }, []);
  // After every render as well as on a resize: a rack is held at a set
  // width, so gear going in or out of it does not change the content's size.
  useLayoutEffect(fit);
  useLayoutEffect(() => {
    const resized = new ResizeObserver(fit);
    if (outer.current) resized.observe(outer.current);
    if (inner.current) resized.observe(inner.current);
    return () => resized.disconnect();
  }, [fit]);
  return (
    <div className="stage" ref={outer}>
      <div className="stage__floor" />
      <div className="stage__content" ref={inner}>
        <StageContext.Provider value={element}>{children}</StageContext.Provider>
      </div>
    </div>
  );
}
