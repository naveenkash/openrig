// The stage gear stands on: how a pedal, a rack or a pedalboard is scaled and
// placed to fill it.
import { frameClass } from '../ui/classes';
import { createContext, useCallback, useLayoutEffect, useRef, useState, type ReactNode } from 'react';

// How the stage's content is placed: its scale, and how far its base is
// from the bottom of the stage.
interface Placement {
  scale: number;
  bottom: string;
  scene: 'room' | 'rack' | 'board';
  // How far the content runs past the stage, to be scrolled along.
  overflow?: number;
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

// A combo is far taller than its panel, and standing whole on the floor its knobs are small. A click on its
// cloth brings it close up: as large as a head would be, its panel where a head's is, the rest of it running
// down out of the picture.
const HEAD_CLOTH = 104;
function closeUpOn(stage: HTMLElement, content: HTMLElement, combo: HTMLElement): Placement | null {
  const panel = combo.querySelector<HTMLElement>('.amp-panel');
  const whole = standOnFloor(stage, content);
  if (!panel || !whole) return whole;
  // Measured on screen, where the content is already scaled, and taken back to its own size.
  const box = combo.getBoundingClientRect();
  const shown = ((panel.getBoundingClientRect().bottom - box.top) / box.height) * combo.offsetHeight + HEAD_CLOTH;
  const floor = stage.clientHeight * FLOOR;
  const scale = Math.max(whole.scale, Math.min((stage.clientWidth - 40) / content.scrollWidth, (stage.clientHeight - floor - 28) / shown, 1.6));
  return { scale, bottom: `${floor - (content.scrollHeight - shown) * scale}px`, scene: 'room' };
}

// A module rack takes the whole stage, edge to edge, with no room behind it. It is as tall as the stage, and its
// spare blank panels carry it to the far side. One with more slots than fit scrolls.
function fillWithRack(stage: HTMLElement, rack: HTMLElement): Placement | null {
  const spare = rack.querySelector<HTMLElement>('.module-slot--spare');
  const height = rack.offsetHeight;
  if (!spare || !height) return null;
  const scale = stage.clientHeight / height;
  const fitted = spare.offsetLeft; // the rack's own end plate and slots
  const width = Math.max(stage.clientWidth, fitted * scale);
  rack.style.width = `${width / scale}px`;
  return { scale, bottom: '0px', scene: 'rack', overflow: width - stage.clientWidth };
}

// Pedals stand on the floor, seen from above, and the floor is the whole
// stage: the board is scaled to fit its row of pedals and stretched to the
// stage's edges, so gear can be dropped anywhere on it. A longer row than
// AT_ONCE pedals keeps that size and scrolls. The stompboxes set the height:
// a rocker pedal is taller, and runs off the bottom.
const AT_ONCE = 5;
const EDGE = 32; // room either side of them
const STOMP = 286;
const AROUND = 84; // the plugs above, the shadow below

function fillWithBoard(stage: HTMLElement, board: HTMLElement): Placement | null {
  const row = board.querySelector<HTMLElement>('.pedalboard__row');
  if (!row?.offsetWidth) return null;
  const units = [...row.querySelectorAll<HTMLElement>('.pedal-slot > :not(.pedal-rocker)')];
  const height = Math.max(STOMP, ...units.map((unit) => unit.offsetHeight)) + AROUND;
  const next = row.children[AT_ONCE];
  const first = row.children[0];
  const shown = next instanceof HTMLElement && first instanceof HTMLElement ? next.offsetLeft - first.offsetLeft + EDGE : row.offsetWidth;
  const scale = Math.min(stage.clientWidth / shown, stage.clientHeight / height, 2);
  const width = Math.max(stage.clientWidth, row.offsetWidth * scale);
  board.style.width = `${width / scale}px`;
  board.style.height = `${stage.clientHeight / scale}px`;
  return { scale, bottom: '0px', scene: 'board', overflow: width - stage.clientWidth };
}

// The stage's own element, for what is drawn over the whole of it.
export const StageContext = createContext<HTMLElement | null>(null);

// Scales its content to fit, so faceplates keep their proportions in any
// window size. The placement is written straight to the elements: it is
// measured from them, and a rack's width has to change in the same step
// as its scale.
// `strips`, one for each unit in order, go in a bar below it, each kept under its own unit.
export function Stage({ strips, children }: { strips?: ReactNode; children: ReactNode }) {
  const outer = useRef<HTMLDivElement>(null);
  const [element, setElement] = useState<HTMLElement | null>(null);
  useLayoutEffect(() => setElement(outer.current), []);
  const inner = useRef<HTMLDivElement>(null);
  const bar = useRef<HTMLDivElement>(null);
  const pan = useRef(0); // pixels the content is moved along by, when it is wider than the stage
  const seen = useRef<HTMLElement | null>(null);
  const lastRack = useRef<HTMLElement | null>(null);
  const closeUp = useRef(false); // a combo seen close up, after a click on its cloth
  const fit = useCallback(() => {
    const stage = outer.current;
    const content = inner.current;
    if (!stage || !content) return;
    const rack = content.querySelector<HTMLElement>('.lunchbox--fill');
    const board = content.querySelector<HTMLElement>('.pedalboard');
    const combo = closeUp.current ? content.querySelector<HTMLElement>('.amp-head--combo') : null;
    const placed = rack
      ? fillWithRack(stage, rack)
      : board
        ? fillWithBoard(stage, board)
        : combo
          ? closeUpOn(stage, content, combo)
          : standOnFloor(stage, content);
    if (!placed) return;
    stage.dataset.scene = placed.scene;
    stage.classList.toggle('is-close-up', !!combo);
    content.style.bottom = placed.bottom;
    const reach = (placed.overflow ?? 0) / 2;
    // A rack is seen from its end plate on.
    if (rack && rack !== lastRack.current) pan.current = reach;
    lastRack.current = rack;
    // Another pedal chosen: bring it into view.
    const chosen = reach ? content.querySelector<HTMLElement>('.board-slot.is-chosen') : null;
    if (chosen && chosen !== seen.current) {
      const middle = chosen.offsetLeft + chosen.offsetWidth / 2;
      const half = stage.clientWidth / 2 - (chosen.offsetWidth / 2 + 40) * placed.scale;
      const from = (middle - (chosen.offsetParent as HTMLElement).offsetWidth / 2) * placed.scale;
      pan.current = Math.min(-from + half, Math.max(-from - half, pan.current));
    }
    seen.current = chosen;
    pan.current = Math.max(-reach, Math.min(reach, pan.current));
    stage.classList.toggle('is-more-left', pan.current < reach - 1);
    stage.classList.toggle('is-more-right', pan.current > 1 - reach);
    content.style.transform = `translateX(calc(-50% + ${pan.current}px)) scale(${placed.scale})`;
    if (bar.current) alignStrips(bar.current, stage, content, placed);
  }, []);
  const scroll = (by: number) => {
    pan.current -= by;
    fit();
  };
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
    <>
      <div
        className="stage"
        ref={outer}
        onClick={(e) => {
          // A combo's cloth brings its panel close up, and steps back again.
          if (!(e.target as Element).closest('.amp-head--combo .amp-head__grille')) return;
          closeUp.current = !closeUp.current;
          e.currentTarget.classList.add('is-eased'); // the move is eased; first placing it is not
          fit();
        }}
        onWheel={(e) => {
          // A knob under the pointer turns; anywhere else scrolls along the pedals.
          if (!(e.target as Element).closest('[role="slider"]')) scroll(Math.abs(e.deltaX) > Math.abs(e.deltaY) ? e.deltaX : e.deltaY);
        }}
        onDragOver={(e) => {
          const r = e.currentTarget.getBoundingClientRect();
          if (e.clientX < r.left + 60) scroll(-14);
          else if (e.clientX > r.right - 60) scroll(14);
        }}
      >
        <div className="stage__content" ref={inner}>
          <StageContext.Provider value={element}>{children}</StageContext.Provider>
        </div>
        <span
          className={`${moreClass} left-0 [background:linear-gradient(90deg,rgba(0,0,0,0.75),transparent)] in-[.is-more-left]:opacity-100`}
          aria-hidden="true"
        />
        <span
          className={`${moreClass} right-0 [background:linear-gradient(270deg,rgba(0,0,0,0.75),transparent)] in-[.is-more-right]:opacity-100`}
          aria-hidden="true"
        />
      </div>
      {strips && (
        <div ref={bar} className={barClass} role="group" aria-label="Units">
          {strips}
        </div>
      )}
    </>
  );
}

// Each strip as wide as its unit's place: a pedal's reaches into the gaps beside it.
function alignStrips(bar: HTMLElement, stage: HTMLElement, content: HTMLElement, { scale, scene }: Placement) {
  const from = stage.getBoundingClientRect().left;
  const reach = scene === 'board' ? 9 * scale : -2;
  const places = [...content.querySelectorAll('.board-slot')].map((slot) => slot.getBoundingClientRect());
  places.forEach(({ left, width }, i) => {
    const strip = bar.children[i];
    if (!(strip instanceof HTMLElement)) return;
    strip.style.left = `${left - from - reach}px`;
    strip.style.width = `${width + 2 * reach}px`;
  });
}

const barClass = `relative z-2 flex-none h-46 overflow-hidden [border-top:1px_solid_#000] [box-shadow:var(--bevel)] ${frameClass}`;

// Shade at an edge of the stage with more pedals past it.
const moreClass = 'absolute inset-y-0 w-46 z-3 pointer-events-none opacity-0 [transition:opacity_0.2s]';
