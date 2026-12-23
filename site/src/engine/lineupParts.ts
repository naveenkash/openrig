// Drawing all the gear: where each piece stands on the stage and in the line-up, and the wall. lineup.ts drives it.
import { paint, rides } from './live';
import { clamp } from './math';

export interface Piece {
  type: string;
  wall: string;
}
/** One of the small pieces along the bottom, and where it has got to. */
export interface Small {
  el: HTMLElement;
  wide: number;
  x: number;
  y: number;
  size: number;
  wait: number; // ms before it comes up onto the line
}
const near = (d: number) => Math.exp((-d * d) / 7); // 1 at the hand, fading over about four pieces

/** Where each small piece stands. Those by the hand get their full room; the rest share what is left. */
export function spread(wide: number[], hand: number, room: number): { x: number; size: number }[] {
  const size = wide.map((_, i) => 1 + near(i - hand)),
    full = wide.map((w, i) => w * size[i] + 5),
    held = full.reduce((sum, w, i) => sum + w * near(i - hand), 0),
    loose = full.reduce((sum, w, i) => sum + w * (1 - near(i - hand)), 0),
    squeeze = loose > 0 ? clamp((room - held) / loose, 0, 1) : 1;
  const step = full.map((w, i) => w * (near(i - hand) + (1 - near(i - hand)) * squeeze));
  let x = Math.max(0, (room - step.reduce((a, b) => a + b, 0)) / 2);
  const middles = step.map((w) => (x += w) - w / 2);
  // Pieces overlap when it is tight, so the end ones are held in by their whole width.
  const from = middles[0],
    to = middles.at(-1)!,
    first = Math.max(from, full[0] / 2),
    end = Math.min(to, room - full.at(-1)! / 2);
  return middles.map((m, i) => ({ x: to > from ? first + ((m - from) / (to - from)) * (end - first) : m, size: size[i] }));
}

/** Where a piece `d` places from the middle of the stage stands. */
function stand(d: number, apart: number) {
  const far = Math.abs(d),
    first = Math.min(1, far),
    rest = Math.max(0, far - 1);
  return { x: Math.sign(d) * (first * apart + rest * apart * 0.62), scale: Math.max(0.3, 1 - 0.42 * first - 0.07 * rest), turn: clamp(d, -1, 1) * -26 };
}

export function drawStage(stage: HTMLElement, pos: number, apart: number) {
  stage.querySelectorAll<HTMLElement>('[data-slot]').forEach((el) => {
    const d = Number(el.dataset.slot) - pos,
      { x, scale, turn } = stand(d, apart);
    el.style.transform = `translate3d(calc(${x.toFixed(1)}px - 50%),0,0) perspective(1100px) rotateY(${turn.toFixed(2)}deg) scale(${scale.toFixed(4)})`;
    el.style.zIndex = String(20 - Math.round(Math.abs(d)));
  });
  stage.querySelectorAll<HTMLElement>('[data-title]').forEach((el) => {
    el.style.transform = `translate3d(calc(${((Number(el.dataset.title) - pos) * innerWidth).toFixed(1)}px - 50%),0,0)`; // painted on its wall, and moves with it
  });
}

/** Each piece's wall is as wide as the screen, and runs softly into the ones beside it, as on the page. */
export function wallBehind(wallAt: (i: number) => string, pos: number) {
  const i = Math.floor(pos),
    past = pos - i,
    stops = [0, 1, 2].flatMap((n) => {
      const seam = (n - past) * 100;
      return [`${paint(wallAt(i + n - 1))} ${(seam - 30).toFixed(1)}%`, `${paint(wallAt(i + n))} ${(seam + 30).toFixed(1)}%`];
    });
  return `linear-gradient(to right in oklab, ${stops.join(', ')})`;
}

/** Moves the line-up a frame on. Returns whether anything is still on its way. */
export function drawLine(small: Map<string, Small>, pieces: Piece[], hand: number, room: number, k: number, dt: number) {
  const list = pieces.map((p) => small.get(p.type)!),
    at = spread(
      list.map((s) => s.wide),
      hand,
      room,
    );
  let busy = false;
  const place = (s: Small, x: number, y: number, size: number) => {
    if (s.wait > 0 && rides()) {
      s.wait -= dt;
      busy = true;
      return;
    }
    s.x += (x - s.x) * k;
    s.y += (y - s.y) * k;
    s.size += (size - s.size) * k;
    if (Math.abs(x - s.x) + Math.abs(y - s.y) > 0.2 || Math.abs(size - s.size) > 0.004) busy = true;
    s.el.style.transform = `translate3d(${s.x.toFixed(1)}px,${s.y.toFixed(1)}px,0) translateX(-50%) scale(${s.size.toFixed(3)})`;
  };
  list.forEach((s, i) => {
    s.el.style.zIndex = String(Math.round(at[i].size * 100));
    place(s, at[i].x, 0, at[i].size);
  });
  const up = new Set(list);
  small.forEach((s) => up.has(s) || place(s, s.x, 200, 0.8)); // what the search leaves out sinks below the line
  return busy;
}
