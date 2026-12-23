// The motion of all the gear: one piece on the stage with its neighbours leaning away,
// and the whole collection standing small along the bottom, swelling under the hand. React puts the pieces on the page (AllGear.tsx); this only moves them.
import { listen } from './lineupHand';
import { drawLine, drawStage, wallBehind, type Piece, type Small } from './lineupParts';
import { onMode, paint, rides, textOn, type Wall } from './live';
import { clamp } from './math';
import { makeSand } from './sand';

export function startLineup(box: HTMLElement, on: { reach(i: number): void; rest(i: number): void }) {
  const quit = new AbortController(),
    stage = box.querySelector<HTMLElement>('[data-stage]')!,
    line = box.querySelector<HTMLElement>('[data-line]')!;
  let pieces: Piece[] = [],
    small = new Map<string, Small>(),
    goal = 0,
    pos = 0,
    home = 0, // the last piece it rested on
    told = -1,
    resting = false,
    over: number | null = null, // how far along the line-up the pointer is, 0 to 1
    frame = 0,
    then = 0;
  const last = () => Math.max(0, pieces.length - 1);
  const apart = () => stage.clientWidth * Number(innerWidth <= 700 ? box.dataset.apartSmall : box.dataset.apart);
  const wallAt = (i: number) => (pieces[clamp(i, 0, last())]?.wall ?? 'silver') as Wall;
  const hand = { x: -999, y: -999, tx: -999, ty: -999 }, // the pointer, which the sand parts round
    ground = { along: 0, hand, wallAt },
    sand = makeSand(box.querySelector<HTMLCanvasElement>('[data-sand]')!, ground);

  sand?.setPlate();

  const wake = () => {
    if (frame) return;
    then = performance.now();
    frame = requestAnimationFrame(draw);
  };
  function go(to: number) {
    goal = home = clamp(Math.round(to), 0, last());
    if (Math.abs(goal - pos) > 5) pos = goal - Math.sign(goal - pos) * 4; // a long way off, only the end of the trip is shown
    resting = false;
    wake();
  }
  /** After a push of any size it comes to rest on a piece, and on another one if it was meant. */
  const rest = () => {
    const moved = goal - home;
    go(Math.abs(moved) > 0.12 ? home + Math.sign(moved) * Math.max(1, Math.round(Math.abs(moved))) : home);
  };
  const aim = (to: number) => {
    goal = clamp(to, 0, last());
    wake();
  };

  function draw(now: number) {
    const dt = Math.min(50, now - then),
      k = rides() ? 1 - Math.exp(-dt / 120) : 1;
    then = now;
    pos += (goal - pos) * k;
    if (Math.abs(goal - pos) < 0.0008) pos = goal;
    const here = clamp(Math.round(pos), 0, last());
    drawStage(stage, pos, apart());
    box.style.backgroundImage = wallBehind(wallAt, pos);
    box.style.setProperty('--bg', paint(wallAt(here)));
    box.style.setProperty('--fg', textOn(wallAt(here)));
    const busy = drawLine(small, pieces, over === null ? pos : over * last(), line.clientWidth, k, dt);
    hand.x += (hand.tx - hand.x) * k;
    hand.y += (hand.ty - hand.y) * k;
    ground.along = pos;
    if (rides()) sand?.drift(dt);
    else {
      sand?.setPlate();
      sand?.show(true);
    }
    if (here !== told && pieces.length) on.reach((told = here));
    if (!resting && pos === goal && goal === home && pieces.length) {
      resting = true;
      on.rest(home);
    }
    frame = rides() || busy ? requestAnimationFrame(draw) : 0; // the sand never lies still
  }

  listen({
    box,
    stage,
    line,
    signal: quit.signal,
    goal: () => goal,
    apart,
    aim,
    rest,
    go,
    sweep: (share) => go(share * last()),
    point(x, y) {
      if (hand.tx < -900) Object.assign(hand, { x, y });
      Object.assign(hand, { tx: x, ty: y });
    },
    feel(share) {
      over = share;
      wake();
    },
  });
  addEventListener('resize', wake, { signal: quit.signal });
  onMode.add(wake);

  return {
    go,
    step: (by: number) => go(home + by),
    /** React has put new pieces on the page: these are the ones to show, starting at one of them. */
    show(list: Piece[], at: number) {
      const old = small;
      small = new Map();
      line.querySelectorAll<HTMLElement>('[data-small]').forEach((el, i) => {
        const type = el.dataset.small!,
          same = old.get(type);
        small.set(
          type,
          same?.el === el ? same : { el, wide: el.offsetWidth, x: (line.clientWidth * i) / 60, y: 200, size: 1, wait: 250 + Math.min(i * 16, 800) },
        );
      });
      const fresh = ![...small.keys()].some((type) => old.has(type));
      pieces = list;
      told = -1;
      resting = false;
      goal = home = clamp(at, 0, last());
      pos = fresh ? goal - 2.4 : clamp(pos, goal - 3, goal + 3); // the first one rides in from the right
      wake();
    },
    stop() {
      quit.abort();
      onMode.delete(wake);
      cancelAnimationFrame(frame);
    },
  };
}
