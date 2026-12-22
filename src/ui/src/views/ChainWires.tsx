// The wires between the zones of the chain strip.
import { wireClass } from '../ui/classes';
import { useLayoutEffect, useRef, useState } from 'react';

export type Tone = 'main' | 'branch' | 'di';

interface Wire {
  d: string;
  tone: Tone | 'target';
  off?: boolean;
  // Drawn whole, even where the straight line beside it is broken.
  whole?: boolean;
}

// A path through points, turning each corner on a radius.
function route(points: [number, number][], radius: number): string {
  let d = `M${points[0]![0]} ${points[0]![1]}`;
  for (let i = 1; i < points.length; i++) {
    const [x, y] = points[i]!;
    const next = points[i + 1];
    if (!next) {
      d += ` L${x} ${y}`;
      break;
    }
    const [px, py] = points[i - 1]!;
    const r = Math.min(radius, Math.hypot(x - px, y - py) / 2, Math.hypot(next[0] - x, next[1] - y) / 2);
    const toward = (ax: number, ay: number) => {
      const len = Math.hypot(ax - x, ay - y) || 1;
      return [x + ((ax - x) / len) * r, y + ((ay - y) / len) * r];
    };
    const [ax, ay] = toward(px, py);
    const [bx, by] = toward(next[0], next[1]);
    d += ` L${ax} ${ay} Q${x} ${y} ${bx} ${by}`;
  }
  return d;
}

interface Drawing {
  w: number;
  h: number;
  wires: Wire[];
  heads: [number, number][];
  // Where the straight lines are broken: the signal has left the amp for its effects loop.
  breaks: { x: number; y: number; w: number }[];
}

// Where every wire runs, from where the gear is on screen now.
function measureWires(root: HTMLElement): Drawing | null {
  const origin = root.getBoundingClientRect();
  const box = (el: Element) => {
    const r = el.getBoundingClientRect();
    return {
      left: r.left - origin.left,
      right: r.right - origin.left,
      top: r.top - origin.top,
      bottom: r.bottom - origin.top,
      cx: (r.left + r.right) / 2 - origin.left,
      cy: (r.top + r.bottom) / 2 - origin.top,
    };
  };
  const px = (n: number) => Math.round(n) + 0.5; // on the pixel grid, so straight runs are crisp
  const cable = (lane: Element) => px(box(lane).top + parseFloat(getComputedStyle(lane).getPropertyValue('--cable-y') || '0'));
  const jacks = root.querySelectorAll(':scope > .chain-icon--jack');
  const first = jacks[0];
  const last = jacks[jacks.length - 1];
  if (!first || !last) return null;
  const input = box(first);
  const output = box(last);
  const mainY = px(input.cy);
  const lineOf = (el: Element) => {
    const lane = el.closest('.lane');
    return lane ? cable(lane) : mainY;
  };
  const wires: Wire[] = [];

  for (const lanes of root.querySelectorAll('.lanes')) {
    const rows = [...lanes.children].filter((c): c is HTMLElement => c instanceof HTMLElement && c.classList.contains('lane'));
    if (rows.length < 2) continue;
    const span = box(lanes);
    const from = cable(rows[0]!);
    for (const row of rows.slice(1)) {
      const y = cable(row);
      const off = row.classList.contains('is-off');
      if (row.dataset.tone === 'di') {
        // Out of the bottom of the DI box, along under the gear, and into the mixer below the main line.
        const chip = lanes.querySelector(':scope > .lane > .di-chip');
        const mixer = root.querySelector(':scope > .chain-icon--mixer');
        if (!chip || !mixer) continue;
        const c = box(chip);
        const m = box(mixer);
        const turn = px(m.left - 15);
        const entry = px(m.cy + 13);
        wires.push({
          tone: 'di',
          off,
          d: route(
            [
              [px(c.cx), c.bottom - 2],
              [px(c.cx), y],
              [turn, y],
              [turn, entry],
              [m.left + 2, entry],
            ],
            11,
          ),
        });
      } else {
        const left = px(span.left + 4);
        const right = px(span.right - 4);
        wires.push({
          tone: row.dataset.tone === 'branch' ? 'branch' : 'main',
          off,
          d: route(
            [
              [left - 14, from],
              [left, from],
              [left, y],
              [right, y],
              [right, from],
              [right + 14, from],
            ],
            11,
          ),
        });
      }
    }
  }

  const breaks: Drawing['breaks'] = [];
  for (const loop of root.querySelectorAll('.zone[data-zone$=".loop"]')) {
    const amp = loop.previousElementSibling?.querySelector('[data-thumb]');
    if (!amp) continue;
    const compact = loop.classList.contains('is-compact');
    const y = lineOf(loop);
    const under = px(y + (compact ? 27 : 50));
    const empty = loop.querySelector('.zone__empty');
    // Up into an empty loop's box, or up in front of the first unit in it.
    const entry = px(empty ? box(empty).cx : box(loop).left + (compact ? 1 : 2));
    const from = px(box(amp).cx);
    const points: [number, number][] = [
      [from, y],
      [from, under],
      [entry, under],
      [entry, y],
    ];
    if (!empty) points.push([entry + 12, y]);
    wires.push({ tone: loop.closest('[data-tone="branch"]') ? 'branch' : 'main', whole: true, d: route(points, compact ? 8 : 11) });
    breaks.push({ x: from, y: y - 12, w: entry + (empty ? 0 : 8) - from });
  }

  // The main line: out of the lead's plug, then into the loudspeaker as two, left and right.
  const start = px(input.right + 3);
  const fork = px(output.left - 28);
  const end = px(output.left - 8);
  wires.push({ tone: 'main', d: `M${start + 6} ${mainY} L${fork} ${mainY}` });
  const sides = [mainY - 7, mainY + 7];
  for (const y of sides)
    wires.push({
      tone: 'main',
      d: route(
        [
          [fork, mainY],
          [fork, y],
          [end + 2, y],
        ],
        4,
      ),
    });
  // Lit where the gear in hand can go.
  for (const zone of root.querySelectorAll('.zone.is-target')) {
    const y = lineOf(zone);
    wires.push({ tone: 'target', whole: true, d: `M${box(zone).left} ${y} L${box(zone).right} ${y}` });
  }

  return {
    w: root.offsetWidth,
    h: root.offsetHeight,
    wires,
    breaks,
    heads: [[start, mainY], ...sides.map((y): [number, number] => [end, y])],
  };
}

// Every line of the strip, drawn in one layer under the gear from where the
// gear actually is: the main line from input to output, each extra lane
// leaving it and coming back, the amp's effects loop leaving from under the amp and coming up at the gear in it, and the DI line from its box to the mixer.
export function Wires() {
  const ref = useRef<SVGSVGElement>(null);
  const [drawn, setDrawn] = useState<Drawing>({ w: 0, h: 0, wires: [], heads: [], breaks: [] });
  useLayoutEffect(() => {
    const svg = ref.current;
    const root = svg?.parentElement;
    if (!svg || !root) return;
    const measure = () => {
      const next = measureWires(root);
      if (next) setDrawn((prev) => (JSON.stringify(prev) === JSON.stringify(next) ? prev : next));
    };
    // Once per burst of changes, after they have all been made.
    let queued = false;
    let live = true;
    const later = () => {
      if (queued) return;
      queued = true;
      queueMicrotask(() => {
        queued = false;
        if (live) measure();
      });
    };
    const sizes = new ResizeObserver(later);
    sizes.observe(root);
    if (root.parentElement) sizes.observe(root.parentElement);
    // Gear swapped for gear of the same size moves nothing the observer sees.
    const changes = new MutationObserver((list) => list.some((m) => !svg.contains(m.target)) && later());
    changes.observe(root, { childList: true, subtree: true, attributes: true, attributeFilter: ['class'] });
    measure();
    return () => {
      live = false;
      sizes.disconnect();
      changes.disconnect();
    };
  }, []);
  return (
    <svg ref={ref} className="wires absolute left-0 top-0 z-0 pointer-events-none overflow-visible" width={drawn.w} height={drawn.h} aria-hidden="true">
      <mask id="chain-breaks" maskUnits="userSpaceOnUse" x="0" y="0" width={drawn.w} height={drawn.h}>
        <rect width={drawn.w} height={drawn.h} fill="#fff" />
        {drawn.breaks.map((b) => (
          <rect key={`${b.x} ${b.y}`} x={b.x} y={b.y} width={b.w} height="24" fill="#000" />
        ))}
      </mask>
      {drawn.wires.map((w, i) => (
        <g key={i} className={`${wireClass} is-${w.tone} ${w.off ? 'is-off' : ''}`} mask={w.whole ? undefined : 'url(#chain-breaks)'}>
          <path
            className="[fill:none] [stroke-linecap:butt] [stroke-linejoin:round] [&&]:[stroke:var(--c)] [&&]:[stroke-width:8] opacity-16 group-[.is-off]/wire:hidden"
            d={w.d}
          />
          <path
            className="[fill:none] [stroke-linecap:butt] [stroke-linejoin:round] [&&]:[stroke:var(--c)] [&&]:[stroke-width:2] [filter:drop-shadow(0_0_2.5px_var(--c))] group-[.is-off]/wire:[filter:none]"
            d={w.d}
          />
          <path
            className="[fill:none] [stroke-linecap:butt] [stroke-linejoin:round] [&&]:[stroke:var(--hi)] [&&]:[stroke-width:0.6] opacity-60 group-[.is-off]/wire:hidden"
            d={w.d}
          />
        </g>
      ))}
      {drawn.heads.map(([x, y], i) => (
        <g key={`h${i}`} className={`${wireClass} is-main`}>
          <path
            className="in-[.wire]:[fill:var(--hi)] in-[.wire]:[stroke:var(--c)] in-[.wire]:[stroke-width:1] in-[.wire]:[stroke-linejoin:round] in-[.wire]:[filter:drop-shadow(0_0_3px_var(--c))]"
            d={`M${x} ${y - 4} L${x + 8} ${y} L${x} ${y + 4} Z`}
          />
        </g>
      ))}
    </svg>
  );
}
