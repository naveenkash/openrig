// The ride. The whole page is one long wall that slides past as you scroll. The
// browser keeps the scrollbar: this only turns "how far down" into "where along
// the cable". Each panel stops while you read it, and a panel with several
// things to show (or too tall or too wide for the screen) uses its stop to show
// them. With reduced motion there is no ride and the panels are an ordinary page.
import { makeCable } from './cable';
import { isPale, live, onMode, paint, rides, textOn, type Wall } from './live';
import { clamp, placeOf, smooth } from './math';
import { makeSand } from './sand';

export interface Panel {
  el: HTMLElement;
  i: number;
  wall: HTMLElement;
  steps: number;
  slider: HTMLElement | null;
  at: number;
  from: number;
  len: number;
  over: number;
  slide: number;
  q: number;
  pan: number;
  far: boolean;
  met: boolean;
}
interface Knot {
  p: Panel;
  x: number;
  y: number;
  slack: number;
  fixed?: boolean;
  drift?: boolean;
  end?: boolean;
}
export interface Stage {
  pin: HTMLElement;
  panels: Panel[];
  knots: Knot[];
  W: number;
  H: number;
  along: number;
  wallAt(i: number): Wall;
  gearAt: number[]; // which knots are the pedals, amp and cab the light changes in
  hand: { x: number; y: number; tx: number; ty: number };
}

/** A panel with steps says here how to show one. Keyed by the panel's id. */
type ShowStep = (step: number, dir: number, quiet: boolean) => void;
export const steppers = new Map<string, ShowStep>();

let chooser: ((id: string, step: number) => void) | null = null;
/** A click inside a stepped panel: the scroll moves to match, so the two never disagree. */
export function chooseStep(id: string, step: number) {
  if (chooser) chooser(id, step);
  else steppers.get(id)?.(step, 1, false);
}

const find = <T extends HTMLElement>(s: string, el: ParentNode = document) => el.querySelector<T>(s)!;
const all = (s: string, el: ParentNode = document) => [...el.querySelectorAll<HTMLElement>(s)];

export function startRide() {
  const RIDE = rides(),
    quit = new AbortController(),
    { signal } = quit,
    watchers: (ResizeObserver | MutationObserver)[] = [];
  const watch = (el: Element, fn: () => void) => {
    const o = new ResizeObserver(fn);
    o.observe(el);
    watchers.push(o);
  };
  const pin = find('.pin'),
    page = find('main'),
    nav = find('.nav'),
    brand = find('.brand'),
    letters = [...brand.children] as HTMLElement[],
    plug = find('.plug'),
    plugLead = find('.plug__lead'),
    walls = find('.walls');
  const panels: Panel[] = all('.panel').map((el, i) => ({
    el,
    i,
    wall: walls.children[i] as HTMLElement,
    steps: Number(el.dataset.steps) || 0,
    slider: el.querySelector<HTMLElement>('[data-slide]'),
    at: -1,
    from: 0,
    len: 0,
    over: 0,
    slide: 0,
    q: 0,
    pan: 0,
    far: false,
    met: false,
  }));
  const lastPanel = panels.at(-1)!;
  const wallAt = (i: number) => panels[clamp(i, 0, panels.length - 1)].el.dataset.wall as Wall;
  const stage: Stage = { pin, panels, knots: [], W: 0, H: 0, along: 0, wallAt, gearAt: [], hand: { x: -999, y: -999, tx: -999, ty: -999 } };
  const canvas = find<HTMLCanvasElement>('.sand'),
    sand = makeSand(canvas, stage);
  const redraw = () => (RIDE ? undefined : sand?.show(true));
  onMode.add(redraw);
  let stopped = false,
    frame = 0;
  const stop = () => {
    stopped = true;
    quit.abort();
    watchers.forEach((o) => o.disconnect());
    cancelAnimationFrame(frame);
    onMode.delete(redraw);
    chooser = null;
  };
  matchMedia('(prefers-reduced-motion: reduce)').addEventListener('change', () => location.reload(), { signal });

  if (!RIDE) {
    const home = canvas.parentElement!,
      next = canvas.nextSibling;
    find('.hero').prepend(canvas);
    all('[data-in]').forEach((el) => el.classList.add('in'));
    panels.forEach((p) => p.el.classList.add('is-here'));
    plug.classList.add('is-in');
    if (sand)
      document.fonts.ready.then(() => {
        if (!stopped)
          watch(canvas, () => {
            sand.setPlate();
            sand.show();
          });
      }); // the same sand, lying still
    return () => {
      stop();
      home.insertBefore(canvas, next);
    };
  }
  if (sand)
    document.fonts.ready.then(() => {
      if (!stopped) sand.setPlate();
    });
  const flow = makeCable(find<HTMLCanvasElement>('.cable'), stage);
  const navLinks = all('.nav a, .mode').map((el) => ({
    el,
    x: 0,
    pale: undefined as boolean | undefined,
    to: panels.findIndex((p) => `#${p.el.id}` === el.getAttribute('href')),
  }));
  const small = { x: 0, y: 0, scale: 1, spots: [] as number[], top: 0 }; // where the title ends up, in the navbar's corner, and its letters at full size
  let travel = 0,
    total = 0,
    shown = 0,
    rideTime = 0,
    cableTime = 0,
    navAt = -1,
    going = 0;

  function measure() {
    const here = stage.W ? { ...spot(shown), s: shown } : null;
    const W = (stage.W = pin.clientWidth),
      H = (stage.H = find('.stop').offsetHeight); // 100svh, which holds still while a phone's toolbar slides
    travel = H * 1.05;
    const narrow = innerWidth <= 980,
      knots: Knot[] = [];
    let from = 0;
    panels.forEach((p) => {
      p.over = p.el.offsetHeight - H;
      if (p.over < 16) p.over = 0;
      p.slide = p.slider ? Math.max(0, p.slider.scrollWidth - W) : 0;
      p.from = from;
      p.len = Math.max(p.i ? H * 0.22 : 0, p.over, p.steps * H * 0.34, p.slide / 1.7);
      from += p.len + (p === lastPanel ? 0 : travel);
      ((narrow && p.el.dataset.pathSmall) || p.el.dataset.path!).split(' ').forEach((bit) => {
        if (bit[0] !== '@' && bit[0] !== '=') {
          // a point on the wall; low ones run along the foot of the panel, wherever that is
          const [x, y] = bit.split(',').map(Number),
            low = y > 0.9;
          knots.push({ p, x: x * W, y: y * H + (low ? p.over : 0), slack: 1, fixed: !low });
          return;
        }
        const el = find(bit.slice(1), p.el),
          o = placeOf(el, p.el);
        if (bit[0] === '=') {
          // laid out straight, for the gear to stand on
          const y = o.y + o.h - 2;
          knots.push({ p, x: 0, y, slack: 0 }, { p, x: W, y, slack: 0 });
        } else knots.push({ p, x: el === plugLead ? o.x + 14 : o.x + o.w / 2, y: o.y + o.h / 2, slack: 0, drift: el.matches('.piece'), end: el === plugLead });
      });
    });
    const type = parseFloat(getComputedStyle(brand).fontSize);
    small.spots = letters.map((l) => l.offsetLeft);
    small.top = letters[0].offsetTop;
    small.scale = 24 / type;
    small.x = parseFloat(getComputedStyle(nav).paddingLeft) - brand.offsetLeft - (small.spots[0] + type * 0.02) * small.scale;
    small.y = nav.offsetHeight / 2 - brand.offsetTop - (brand.offsetHeight / 2) * small.scale;
    total = from;
    stage.knots = knots;
    stage.gearAt = knots.flatMap((o, n) => (o.drift ? [n] : []));
    page.style.height = `${total + H}px`;
    panels.forEach((p) => {
      p.far = false;
    });
    if (here) {
      // a resize keeps your place
      const p = panels[here.i],
        next = here.u ? p.from + p.len + here.u * travel : p.from + here.q * p.len;
      if (Math.abs(next - here.s) > 2) scrollTo(0, next);
      shown = next;
    } else shown = scrollY;
  }
  function spot(s: number) {
    const p = panels.findLast((o) => o.from <= s) ?? panels[0],
      past = s - p.from - p.len;
    return { i: p.i, q: p.len ? clamp((s - p.from) / p.len) : 0, u: past > 0 ? clamp(past / travel) : 0 };
  }
  function draw() {
    const { i, u } = spot(shown),
      { W } = stage;
    const along = (stage.along = i + 0.7 * smooth(u) + 0.3 * u); // slow away, slow in, never a sudden rush between
    panels.forEach((p) => {
      const d = p.i - along,
        near = Math.abs(d) < 1.02;
      if (!near && p.far) return;
      p.far = !near;
      p.q = p.len ? clamp((shown - p.from) / p.len) : 0;
      p.pan = p.over * p.q;
      const x = near ? d * W : Math.sign(d) * W * 1.3;
      p.wall.style.transform = `translate3d(${x.toFixed(1)}px,0,0)`;
      p.el.style.transform = `translate3d(${x.toFixed(1)}px,${(-p.pan).toFixed(1)}px,0)`;
      p.el.style.setProperty('--d', clamp(d, -1, 1).toFixed(4));
      if (p.slide) p.slider!.style.transform = `translate3d(${(-p.slide * p.q).toFixed(1)}px,0,0)`;
      const here = Math.abs(d) < 0.5;
      if (!p.met && Math.abs(d) < 0.74) {
        // its words rise once, on the way in, and stay
        p.met = true;
        p.el.classList.add('is-here');
        all('[data-in]', p.el).forEach((el) => el.classList.add('in'));
      }
      if (p.steps && near) {
        const k = Math.min(p.steps - 1, Math.floor(p.q * p.steps));
        if (k !== p.at) {
          steppers.get(p.el.id)?.(k, k > p.at ? 1 : -1, p.at < 0 || !here);
          p.at = k;
        }
      }
    });
    title(clamp(along));
    const gap = clamp(lastPanel.i - along) * W * 0.42; // the plug hangs back and the jack comes to meet it
    plugLead.style.transform = `translate3d(${(-gap).toFixed(1)}px,0,0)`;
    plug.classList.toggle('is-in', gap < 2);
    navLinks.forEach((l) => {
      const wall = wallAt(Math.floor(along + l.x / W)),
        pale = isPale(wall);
      if (pale !== l.pale) {
        l.pale = pale;
        l.el.style.color = textOn(wall);
      }
    });
    const now = Math.round(along);
    if (now !== navAt) {
      navAt = now;
      const mine = navLinks.filter((l) => l.to >= 0 && l.to <= now).at(-1);
      navLinks.forEach((l) => (l === mine && l.to ? l.el.setAttribute('aria-current', 'true') : l.el.removeAttribute('aria-current')));
    }
    nav.classList.toggle('is-over', panels[now].pan > 4);
    nav.style.setProperty('--nav-bg', paint(panels[now].el.dataset.wall!));
  }
  // The title goes to the navbar a letter at a time while the next wall slides
  // in, the O first. Each letter stands right beside the one before it, at
  // whatever size that is by now, so the word is always properly set and its
  // end keeps clear of the next heading. It rises late, to pass under the links.
  function title(u: number) {
    const done = u >= 0.92;
    let x = 0;
    letters.forEach((l, n) => {
      const q = 1 - (1 - clamp((u - n * 0.07) / 0.5)) ** 2,
        size = 1 + (small.scale - 1) * q,
        y = (small.y + small.top * (small.scale - 1)) * q ** 6 - panels[0].pan * (1 - q);
      if (!n) x = small.spots[0] + (small.x + small.spots[0] * (small.scale - 1)) * q;
      l.style.transform = done || !u ? '' : `translate(${(x - small.spots[n]).toFixed(2)}px,${y.toFixed(2)}px) scale(${size.toFixed(5)})`;
      x += (small.spots[n + 1] - small.spots[n]) * size;
    });
    // Once they are all there the link itself takes over, so it can be pressed.
    if (done) brand.style.transform = `translate(${small.x.toFixed(2)}px,${small.y.toFixed(2)}px) scale(${small.scale.toFixed(5)})`;
    else brand.style.transform = u ? '' : `translateY(${-panels[0].pan}px)`;
    brand.classList.toggle('is-small', done);
    brand.tabIndex = done ? 0 : -1; // at full size it would only lead to where you are
  }
  function ride(now: number) {
    // Ease towards the real scroll position. It closes the same share of the gap
    // per second at any frame rate, and by its nature can never overshoot.
    const dt = Math.min(64, now - rideTime);
    rideTime = now;
    const goal = clamp(scrollY, 0, total);
    if (shown !== goal) {
      shown += (goal - shown) * (1 - Math.exp(-dt / 140));
      if (Math.abs(goal - shown) < 0.3) shown = goal;
      draw();
    }
    const visible = scrollY < total + stage.H && !live.covered;
    if (visible) {
      cableTime += dt;
      flow(cableTime, dt);
      sand?.drift(dt);
    }
    frame = visible ? requestAnimationFrame(ride) : 0;
  }
  const wake = () => {
    if (!frame && !stopped) {
      rideTime = performance.now();
      frame = requestAnimationFrame(ride);
    }
  };

  // Going somewhere. Next door slides there; further off, the page dips out and
  // comes back already in place, so nothing rushes past.
  async function go(to: number, focus?: HTMLElement) {
    to = clamp(to, 0, total);
    const turn = ++going;
    if (Math.abs(to - scrollY) < stage.H * 1.7) {
      scrollTo({ top: to, behavior: 'smooth' });
      return;
    }
    // The title dips too if it is about to change size.
    const dips = brand.tabIndex < 0 === to < travel ? [pin] : [pin, brand];
    await Promise.all(dips.map((el) => el.animate({ opacity: [1, 0] }, { duration: 220, easing: 'ease-out', fill: 'forwards' }).finished));
    if (turn === going) {
      scrollTo({ top: to, behavior: 'instant' });
      shown = to;
      draw();
    }
    dips.forEach((el) => {
      el.getAnimations().forEach((a) => a.cancel());
      el.animate({ opacity: [0, 1] }, { duration: 520, easing: 'ease-out' });
    });
    focus?.focus({ preventScroll: true });
  }
  const start = (p: Panel) => p.from + (p.steps ? (p.len / p.steps) * 0.5 : p.over || p.slide ? 0 : p.len / 2);
  // Every place worth stopping at, in order: what the arrow keys and swipes use.
  const places = () =>
    panels.flatMap((p) => {
      if (p.steps) return Array.from({ length: p.steps }, (_, k) => p.from + (p.len * (k + 0.5)) / p.steps);
      if (p.slide) {
        const n = Math.ceil(p.slide / (stage.W * 0.8));
        return Array.from({ length: n + 1 }, (_, k) => p.from + (p.len * k) / n);
      }
      return p.over > 30 ? [p.from, p.from + p.len] : [start(p)];
    });
  function step(dir: number) {
    const to = dir > 0 ? places().find((x) => x > scrollY + 8) : places().findLast((x) => x < scrollY - 8);
    if (to !== undefined) go(to);
  }
  const jump = (to: number) => {
    shown = Math.round(to);
    scrollTo({ top: shown, behavior: 'instant' });
    draw();
  };
  chooser = (id, k) => {
    const p = panels.find((o) => o.el.id === id)!;
    jump(p.from + (p.len * (k + 0.5)) / p.steps);
  };

  const lay = () => {
    if (stopped) return;
    measure();
    draw();
    navLinks.forEach((l) => {
      const r = l.el.getBoundingClientRect();
      l.x = l.el === brand ? r.left : r.left + r.width / 2;
    });
    navAt = -1;
    draw();
  };
  const visit = (hash: string, now = false) => {
    const p = panels.find((o) => o.el.id && `#${o.el.id}` === hash);
    if (!p) return false;
    if (now) jump(start(p));
    else go(p.i ? start(p) : 0, p.el);
    return true;
  };
  lay();
  document.fonts.ready.then(lay);
  let settle = 0;
  watch(pin, () => {
    cancelAnimationFrame(settle);
    settle = requestAnimationFrame(lay);
  });
  // The amps' wall takes the colour of the amp showing, and the navbar has to follow.
  const repaint = new MutationObserver(draw);
  panels.forEach((p) => repaint.observe(p.el, { attributeFilter: ['data-wall'] }));
  watchers.push(repaint);
  const loaded = () => {
    lay();
    if (location.hash) visit(location.hash, true);
  };
  if (document.readyState === 'complete') loaded();
  else addEventListener('load', loaded, { signal });
  addEventListener('scroll', wake, { passive: true, signal });
  wake();

  panels.forEach((p) => {
    p.el.tabIndex = -1;
  });
  addEventListener(
    'click',
    (e) => {
      const href = (e.target as Element).closest('a[href^="#"]')?.getAttribute('href');
      if (href && !e.metaKey && !e.ctrlKey && visit(href)) {
        e.preventDefault();
        history.pushState(null, '', href);
      }
    },
    { signal },
  );
  addEventListener(
    'popstate',
    () => {
      if (!live.covered && !location.hash.startsWith('#gear/') && !visit(location.hash)) go(0); // not while all the gear opens or closes over the page
    },
    { signal },
  );
  // Tabbing to something further along takes the page there.
  pin.addEventListener(
    'focusin',
    (e) => {
      const target = e.target as HTMLElement,
        p = panels.find((o) => o.el !== target && o.el.contains(target));
      if (!p || !target.matches(':focus-visible')) return;
      pin.scrollLeft = pin.scrollTop = 0;
      const o = placeOf(target, p.el),
        low = o.y + o.h + 40 - stage.H;
      if (p.over) {
        if (Math.round(stage.along) !== p.i || o.y < p.pan + 80 || low > p.pan) jump(p.from + clamp(low, 0, p.over));
      } else if (p.slide && p.slider!.contains(target)) jump(p.from + p.len * clamp((o.x - stage.W * 0.4) / p.slide));
      else if (Math.abs(stage.along - p.i) > 0.01) jump(start(p));
    },
    { signal },
  );
  addEventListener(
    'keydown',
    (e) => {
      const dir = e.key === 'ArrowRight' ? 1 : e.key === 'ArrowLeft' ? -1 : 0;
      if (!dir || e.metaKey || e.ctrlKey || e.altKey || (e.target as Element).matches('input')) return;
      e.preventDefault();
      step(dir);
    },
    { signal },
  );
  // Pushing sideways on a trackpad means the same as scrolling.
  pin.addEventListener(
    'wheel',
    (e) => {
      if (Math.abs(e.deltaX) <= Math.abs(e.deltaY) || e.ctrlKey) return;
      e.preventDefault();
      scrollBy({ top: e.deltaX, behavior: 'instant' });
    },
    { passive: false, signal },
  );
  // Dragging sideways: one swipe is one step, and the wide shelves follow the hand.
  let drag: { p: Panel; wide: boolean; x: number; y: number; last: number } | null = null;
  pin.addEventListener(
    'pointerdown',
    (e) => {
      if (e.button || (e.target as Element).closest('input, a')) return;
      const p = panels[Math.round(stage.along)],
        wide = p.slide > 0 && p.slider!.contains(e.target as Node);
      if (e.pointerType !== 'mouse' || wide) drag = { p, wide, x: e.clientX, y: e.clientY, last: e.clientX };
    },
    { signal },
  );
  addEventListener(
    'pointermove',
    (e) => {
      const { hand } = stage;
      if (e.pointerType === 'mouse') {
        if (hand.tx < -900) {
          hand.x = e.clientX;
          hand.y = e.clientY;
        }
        hand.tx = e.clientX;
        hand.ty = e.clientY;
      }
      if (!drag) return;
      if (drag.wide) scrollBy({ top: ((drag.last - e.clientX) * drag.p.len) / drag.p.slide, behavior: 'instant' });
      drag.last = e.clientX;
    },
    { passive: true, signal },
  );
  const drop = (e: PointerEvent) => {
    const dx = drag ? e.clientX - drag.x : 0;
    if (drag && !drag.wide && e.type === 'pointerup' && Math.abs(dx) > 50 && Math.abs(dx) > 1.6 * Math.abs(e.clientY - drag.y)) step(dx < 0 ? 1 : -1);
    drag = null;
  };
  addEventListener('pointerup', drop, { signal });
  addEventListener('pointercancel', drop, { signal });
  return stop;
}
