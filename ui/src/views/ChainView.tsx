// The chain strip (the reference app's Chain View): the whole signal path left to
// right, drawn as lit lines. The main path is yellow; the amp's effects loop
// dips under the gear in it; split chains hang their extra branches below in
// orange; the DI path leaves its blue box and runs underneath [M 3.7]. Click to show a block in the Gear View, drag gear in from the
// browser, drag blocks to reorder or off the strip to remove them,
// right-click for a menu.
import { useLayoutEffect, useRef, useState, type DragEvent, type ReactNode } from 'react';
import type { ChainType, NodeInfo, ZoneInfo } from '../bridge/types';
import { lookFor } from '../gear/looks';
import { GearPicture } from '../gear/GearPicture';
import { currentDrag, endDrag, markDropped, startDrag, useDrag, zoneAccepts } from '../state/dnd';
import { useRig } from '../state/rig';
import { modelMenuItems, useModelClipboard } from '../components/ModelMenu';
import { useSetting } from '../state/settings';
import { ContextMenu, type MenuItem } from '../components/ContextMenu';
import { midiMenuItems } from '../components/MidiLearn';
import { useMidi } from '../state/midi';

const chainTypes: { id: ChainType; label: string }[] = [
  { id: 'single', label: 'Single chain' },
  { id: 'split2', label: 'Two-way split' },
  { id: 'split3', label: 'Three-way split (wet/dry/wet)' },
  { id: 'parallel', label: 'Parallel (stereo)' },
];

type Tone = 'main' | 'branch' | 'di';
type OpenMenu = (e: React.MouseEvent, items: MenuItem[]) => void;

export function ChainView() {
  const rig = useRig();
  const [menu, setMenu] = useState<{ x: number; y: number; items: MenuItem[] } | null>(null);
  const midiState = useMidi();
  if (!rig.rig) return <div className="chain" />;
  const snapshot = rig.rig;
  const type = snapshot.chainType;
  const compact = type !== 'single';
  const tunerOn = (snapshot.globals.find((g) => g.id === 'global.tuner')?.value ?? 0) >= 0.5;
  const zone = (id: string) => snapshot.zones.find((z) => z.id === id);
  const branchZones = (b: number) => snapshot.zones.filter((z) => z.stage === 'branch' && z.lane === b);
  const branches = new Set(snapshot.zones.filter((z) => z.stage === 'branch').map((z) => z.lane)).size;
  const di = zone('di');
  const split = zone('split');
  const master = zone('master');
  const mixer = rig.mixer;
  const diAfter = (mixer?.params.find((p) => p.id === 'di.tap')?.value ?? 0) >= 0.5;
  const diOn = (mixer?.params.find((p) => p.id === 'di.mute')?.value ?? 1) < 0.5;

  const clipboardType = useModelClipboard();
  const openMenu: OpenMenu = (e, items) => {
    e.preventDefault();
    setMenu({ x: e.clientX, y: e.clientY, items });
  };
  const nodeMenu = (e: React.MouseEvent, node: NodeInfo) => {
    rig.select({ kind: 'node', id: node.id });
    openMenu(e, [
      { label: node.bypass ? 'Turn on' : 'Bypass', action: () => rig.setBypass(node.id, !node.bypass) },
      { label: 'Reset to defaults', action: () => rig.resetNode(node.id) },
      ...modelMenuItems(node, clipboardType),
      ...midiMenuItems({ target: 'bypass', node: node.id }, midiState).map((item) => ({
        ...item,
        label: item.label.replace('MIDI Learn', 'MIDI Learn On/Off'),
      })),
      { label: 'Remove', action: () => void rig.removeGear(node.id), danger: true },
    ]);
  };
  const zoneEl = (z: ZoneInfo | undefined, small = compact) => (z ? <Zone key={z.id} zone={z} compact={small} onMenu={nodeMenu} /> : null);

  // Before the split: one stomp zone, or Parallel's left and right inputs.
  const pre =
    type === 'parallel' ? (
      <Lanes>
        {[0, 1].map((side) => (
          <Lane key={side} tone="main" tag={side === 0 ? 'L' : 'R'}>
            {zoneEl(snapshot.zones.find((z) => z.stage === 'pre' && z.lane === side))}
          </Lane>
        ))}
      </Lanes>
    ) : (
      zoneEl(zone('pre'))
    );

  // From the split to the mixer: the stereo effects, then the branches.
  const tags = type === 'parallel' ? ['L', 'R'] : ['A', 'B', 'C'];
  const body = (
    <>
      {split && zoneEl(split)}
      {branches > 1 && type !== 'parallel' && (
        <span className="chain-icon chain-icon--split" title="The signal splits here into the paths below" aria-hidden="true">
          <SplitIcon />
        </span>
      )}
      {branches > 1 ? (
        <Lanes>
          {Array.from({ length: branches }, (_, b) => (
            <Lane key={b} tone={b === 0 || type === 'parallel' ? 'main' : 'branch'} tag={tags[b]}>
              {branchZones(b).map((z) => zoneEl(z))}
            </Lane>
          ))}
        </Lanes>
      ) : (
        branchZones(0).map((z) => zoneEl(z))
      )}
    </>
  );

  // The DI box sits on the main line where the DI is tapped; its blue line
  // drops from the box and runs under everything to the mixer.
  const diBox = di && (
    <button
      type="button"
      className={`di-chip${diOn ? ' is-on' : ''}${rig.selection.kind === 'mixer' ? ' is-selected' : ''}`}
      title={`DI path, tapped ${diAfter ? 'after' : 'before'} the effects${diOn ? '' : ' (muted in the mixer)'}. Right-click to move it.`}
      onClick={() => rig.select({ kind: 'mixer' })}
      onContextMenu={(e) =>
        mixer &&
        openMenu(e, [
          { label: `${diAfter ? '' : '✓ '}Tap before effects`, action: () => rig.setParam(mixer.id, 'di.tap', 0) },
          { label: `${diAfter ? '✓ ' : ''}Tap after effects`, action: () => rig.setParam(mixer.id, 'di.tap', 1) },
          { label: diOn ? 'Mute DI' : 'Unmute DI', action: () => rig.setParam(mixer.id, 'di.mute', diOn ? 1 : 0) },
        ])
      }
    >
      DI
    </button>
  );
  const withDi = (content: ReactNode) =>
    di ? (
      <Lanes>
        <Lane tone="main">
          {diBox}
          {content}
        </Lane>
        <Lane tone="di" off={!diOn}>
          {zoneEl(di, true)}
        </Lane>
      </Lanes>
    ) : (
      content
    );

  return (
    <div className={`chain chain--${type}${compact ? ' chain--compact' : ''}`}>
      <div className="chain__types" role="radiogroup" aria-label="Chain type">
        {chainTypes.map((t) => (
          <button
            key={t.id}
            type="button"
            role="radio"
            aria-checked={type === t.id}
            aria-label={t.label}
            title={t.label}
            className={`chain-type chain-type--${t.id}${type === t.id ? ' is-on' : ''}`}
            onClick={() => type !== t.id && void rig.setChainType(t.id)}
          >
            <ChainTypeIcon type={t.id} />
          </button>
        ))}
      </div>
      <div
        className="chain__scroll"
        onWheel={(e) => {
          if (Math.abs(e.deltaY) > Math.abs(e.deltaX)) e.currentTarget.scrollLeft += e.deltaY;
        }}
      >
        <div className="chain__path">
          <Wires />
          <Endpoint label="IN" selected={rig.selection.kind === 'input'} onClick={() => rig.select({ kind: 'input' })} />
          <button
            type="button"
            className={`chain-icon chain-icon--tuner${rig.selection.kind === 'tuner' ? ' is-selected' : ''}${tunerOn ? ' is-on' : ''}`}
            onClick={() => rig.select({ kind: 'tuner' })}
            title={tunerOn ? 'Tuner (on)' : 'Tuner'}
          >
            <TunerIcon />
          </button>
          {di && !diAfter ? (
            withDi(
              <>
                {pre}
                {body}
              </>,
            )
          ) : (
            <>
              {pre}
              {withDi(body)}
            </>
          )}
          <button
            type="button"
            className={`chain-icon chain-icon--mixer${rig.selection.kind === 'mixer' ? ' is-selected' : ''}`}
            onClick={() => rig.select({ kind: 'mixer' })}
            title="Mixer"
          >
            <MixerIcon />
          </button>
          {zoneEl(master)}
          <Endpoint label="OUT" selected={rig.selection.kind === 'output'} onClick={() => rig.select({ kind: 'output' })} />
        </div>
      </div>
      {menu && <ContextMenu {...menu} onClose={() => setMenu(null)} />}
    </div>
  );
}

// Parallel paths stacked top to bottom. The first lane carries on along the
// line it came from; Wires draws how the others leave it and come back.
function Lanes({ children }: { children: ReactNode }) {
  return <div className="lanes">{children}</div>;
}

function Lane({ tone, tag, off, children }: { tone: Tone; tag?: string; off?: boolean; children: ReactNode }) {
  return (
    <div className={`lane lane--${tone}${off ? ' is-off' : ''}`} data-tone={tone}>
      {tag && <span className="lane__tag">{tag}</span>}
      {children}
    </div>
  );
}

// ------------------------------------------------------------------ wires

interface Wire {
  d: string;
  tone: Tone;
  off?: boolean;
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

// Every line of the strip, drawn in one layer under the gear from where the
// gear actually is: the main line from input to output, each extra lane
// leaving it and coming back, the amp's effects loop dipping under the gear
// in it, and the DI line from its box to the mixer.
function Wires() {
  const ref = useRef<SVGSVGElement>(null);
  const [drawn, setDrawn] = useState<{ w: number; h: number; wires: Wire[]; heads: [number, number][] }>({ w: 0, h: 0, wires: [], heads: [] });
  useLayoutEffect(() => {
    const svg = ref.current;
    const root = svg?.parentElement;
    if (!svg || !root) return;
    const measure = () => {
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
      if (!first || !last) return;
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

      for (const loop of root.querySelectorAll('.zone[data-zone$=".loop"]')) {
        const amp = loop.previousElementSibling?.querySelector('[data-thumb]');
        if (!amp) continue;
        const compact = loop.classList.contains('zone--compact');
        const y = lineOf(loop);
        const under = px(y + (compact ? 31 : 51));
        wires.push({
          tone: loop.closest('.lane--branch') ? 'branch' : 'main',
          d: route(
            [
              [px(box(amp).cx), y],
              [px(box(amp).cx), under],
              [px(box(loop).right + 3), under],
              [px(box(loop).right + 3), y],
            ],
            compact ? 8 : 11,
          ),
        });
      }

      // The main line: out of the lead's plug, into the loudspeaker, an arrowhead at each end.
      const start = px(input.right + 5);
      const end = px(output.left - 15);
      wires.push({ tone: 'main', d: `M${start + 6} ${mainY} L${end + 2} ${mainY}` });
      const next = {
        w: Math.ceil(root.scrollWidth),
        h: Math.ceil(root.scrollHeight),
        wires,
        // An arrowhead in the middle of the gap after the input and of the one before the output.
        heads: [
          [start, mainY],
          [end, mainY],
        ] as [number, number][],
      };
      setDrawn((prev) => (JSON.stringify(prev) === JSON.stringify(next) ? prev : next));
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
    <svg ref={ref} className="wires" width={drawn.w} height={drawn.h} aria-hidden="true">
      {drawn.wires.map((w, i) => (
        <g key={i} className={`wire wire--${w.tone}${w.off ? ' is-off' : ''}`}>
          <path className="wire__glow" d={w.d} />
          <path className="wire__core" d={w.d} />
          <path className="wire__shine" d={w.d} />
        </g>
      ))}
      {drawn.heads.map(([x, y], i) => (
        <g key={`h${i}`} className="wire wire--main">
          <path className="wire__head" d={`M${x} ${y - 5} L${x + 9} ${y} L${x} ${y + 5} Z`} />
        </g>
      ))}
    </svg>
  );
}

function Zone({ zone, compact, onMenu }: { zone: ZoneInfo; compact: boolean; onMenu: (e: React.MouseEvent, n: NodeInfo) => void }) {
  const rig = useRig();
  const drag = useDrag();
  const [insertAt, setInsertAt] = useState<number | null>(null);
  const listRef = useRef<HTMLDivElement>(null);
  const nodes = zone.nodes.map((id) => rig.node(id)).filter((n): n is NodeInfo => !!n);
  const full = nodes.length >= zone.capacity;
  const single = zone.capacity === 1;
  // Gear dropped on an amp or cab swaps it. The single chain's cab zone
  // also has a + slot for a second cab.
  const swaps = single || zone.role === 'cab';

  const canTake = (() => {
    if (!drag || !zoneAccepts(zone, drag.category)) return false;
    if (drag.kind === 'node' && drag.fromZone === zone.id) return true;
    return !full || (swaps && drag.kind === 'gear');
  })();

  const indexFor = (e: DragEvent) => {
    const items = [...(listRef.current?.querySelectorAll<HTMLElement>('[data-thumb]') ?? [])];
    for (let i = 0; i < items.length; i++) {
      const r = items[i]!.getBoundingClientRect();
      if (e.clientX < r.left + r.width / 2) return i;
    }
    return items.length;
  };

  const onDragOver = (e: DragEvent) => {
    if (!canTake) return;
    e.preventDefault();
    e.dataTransfer.dropEffect = 'move';
    setInsertAt(indexFor(e));
  };
  const onDrop = (e: DragEvent) => {
    e.preventDefault();
    const item = currentDrag();
    setInsertAt(null);
    if (!item || !canTake) return;
    markDropped();
    const index = indexFor(e);
    if (item.kind === 'gear') {
      const onPlus = (e.target as HTMLElement).closest('.zone__empty') !== null;
      const over = (e.target as HTMLElement).closest('[data-thumb]');
      const thumbs = [...(listRef.current?.querySelectorAll('[data-thumb]') ?? [])];
      const hit = nodes[Math.max(0, over ? thumbs.indexOf(over) : 0)];
      if (swaps && hit && (full || !onPlus)) void rig.replaceGear(hit.id, item.type);
      else void rig.addGear(zone.id, item.type, index);
    } else {
      void rig.moveGear(item.id, zone.id, index);
    }
  };

  const selected = rig.selection.kind === 'zone' && rig.selection.zone === zone.id;
  return (
    <div
      className={`zone zone--${zone.role} zone--${zone.stage}${compact ? ' zone--compact' : ''}${canTake ? ' is-target' : ''}${drag && !canTake ? ' is-dimmed' : ''}`}
      onDragOver={onDragOver}
      onDragLeave={() => setInsertAt(null)}
      onDrop={onDrop}
      data-zone={zone.id}
      title={compact ? zone.label : undefined}
    >
      {!compact && <div className="zone__label">{zone.label}</div>}
      <div className="zone__items" ref={listRef}>
        {nodes.map((n, i) => (
          <div key={n.id} className="zone__slot">
            {insertAt === i && !swaps && <div className="zone__marker" />}
            <Thumb node={n} zone={zone.id} onMenu={onMenu} />
          </div>
        ))}
        {insertAt === nodes.length && !swaps && nodes.length > 0 && <div className="zone__marker" />}
        {!full && (
          <button
            type="button"
            className={`zone__empty${selected ? ' is-selected' : ''}`}
            title={`Add to ${zone.label}`}
            aria-label={`Add to ${zone.label}`}
            onClick={() => rig.select({ kind: 'zone', zone: zone.id })}
          >
            +
          </button>
        )}
      </div>
    </div>
  );
}

// The room a block's picture has on the chain strip. An amp head or a rack unit is long and low, so it gets more width.
const THUMB = { width: 92, height: 58 };
const LONG_THUMB = { width: 128, height: 58 };

function Thumb({ node, zone, onMenu }: { node: NodeInfo; zone: string; onMenu: (e: React.MouseEvent, n: NodeInfo) => void }) {
  const rig = useRig();
  const look = lookFor(node.type, node.category);
  const [cabsOff] = useSetting('cabBypass', false);
  const selected = rig.selection.kind === 'node' && rig.selection.id === node.id;
  return (
    <div
      role="button"
      tabIndex={0}
      data-thumb
      draggable
      className={`thumb thumb--${look.shape}${selected ? ' is-selected' : ''}${node.bypass || (cabsOff && node.category === 'cab') ? ' is-bypassed' : ''}`}
      title={node.name}
      aria-label={`${node.name}${node.bypass ? ' (bypassed)' : ''}`}
      onClick={() => rig.select({ kind: 'node', id: node.id })}
      onKeyDown={(e) => (e.key === 'Enter' || e.key === ' ') && rig.select({ kind: 'node', id: node.id })}
      onContextMenu={(e) => onMenu(e, node)}
      onDragStart={(e) => startDrag(e, { kind: 'node', id: node.id, category: node.category, fromZone: zone })}
      onDragEnd={(e) => {
        const { dropped } = endDrag();
        // Dragging a block off the chain removes it, as in the reference app.
        if (!dropped && e.dataTransfer.dropEffect === 'none' && isOutsideChain(e.clientX, e.clientY)) void rig.removeGear(node.id);
      }}
    >
      <span className="thumb__body">
        <GearPicture node={node} {...(look.shape === 'amp' || look.shape === 'rack' ? LONG_THUMB : THUMB)} />
        {node.bypass && <span className="thumb__off">OFF</span>}
      </span>
      <span className="thumb__name">{node.name}</span>
    </div>
  );
}

function isOutsideChain(x: number, y: number): boolean {
  const chain = document.querySelector('.chain')?.getBoundingClientRect();
  if (!chain) return false;
  // Browsers report 0,0 for drops outside the window.
  if (x === 0 && y === 0) return true;
  return y < chain.top - 20 || y > chain.bottom + 20;
}

// The two ends of the path: a lead coming in, a loudspeaker going out. No box: they are not gear.
function Endpoint({ label, selected, onClick }: { label: string; selected: boolean; onClick: () => void }) {
  return (
    <button
      type="button"
      className={`chain-icon chain-icon--jack${selected ? ' is-selected' : ''}`}
      onClick={onClick}
      aria-label={label === 'IN' ? 'Input' : 'Output'}
      title={label === 'IN' ? 'Input' : 'Output'}
    >
      <svg viewBox="0 0 32 32" width="34" height="34" aria-hidden="true">
        {label === 'IN' ? (
          // A lead: its plug at the top right, the cable doubling back under it.
          <g fill="none" stroke="currentColor" strokeLinecap="round" strokeLinejoin="round">
            <path d="M13 9.5H9.5a5 5 0 0 0 0 10h13a4.2 4.2 0 0 1 0 8.4H6" strokeWidth="2.2" />
            <rect x="13" y="6.6" width="9" height="5.8" rx="1.6" fill="currentColor" stroke="none" />
            <path d="M22 9.5h4.6" strokeWidth="2.6" />
          </g>
        ) : (
          <g fill="none" stroke="currentColor" strokeWidth="2" strokeLinecap="round" strokeLinejoin="round">
            <path d="M5 12.5h4.6L16 7v18l-6.4-5.5H5z" fill="currentColor" />
            <path d="M20.5 12.4a5.2 5.2 0 0 1 0 7.2M24 9a10 10 0 0 1 0 14" />
          </g>
        )}
      </svg>
    </button>
  );
}

// A tuning fork, ringing.
function TunerIcon() {
  return (
    <svg viewBox="0 0 28 28" width="28" height="28" aria-hidden="true">
      <g fill="none" stroke="currentColor" strokeLinecap="round">
        <path d="M11 6v7a3 3 0 0 0 6 0V6M14 16v7" strokeWidth="2" />
        <path d="M7.4 7.5a7 7 0 0 0 0 7M20.6 7.5a7 7 0 0 1 0 7" strokeWidth="1.5" />
        <path d="M4.3 5.8a11 11 0 0 0 0 10.4M23.7 5.8a11 11 0 0 1 0 10.4" strokeWidth="1.3" opacity="0.6" />
      </g>
    </svg>
  );
}

function MixerIcon() {
  return (
    <svg viewBox="0 0 28 28" width="28" height="28" aria-hidden="true">
      <path d="M8 5v18M14 5v18M20 5v18" fill="none" stroke="currentColor" strokeWidth="1.5" strokeLinecap="round" opacity="0.6" />
      <rect x="5.2" y="14" width="5.6" height="3.6" rx="1" fill="currentColor" />
      <rect x="11.2" y="8" width="5.6" height="3.6" rx="1" fill="currentColor" />
      <rect x="17.2" y="16.5" width="5.6" height="3.6" rx="1" fill="currentColor" />
    </svg>
  );
}

// One line becoming two.
function SplitIcon() {
  return (
    <svg viewBox="0 0 28 28" width="28" height="28" aria-hidden="true">
      <g fill="none" stroke="currentColor" strokeWidth="1.6" strokeLinecap="round" strokeLinejoin="round">
        <path d="M4 14h5M9 14c3 0 2-5 5-5h7M9 14c3 0 2 5 5 5h7" />
        <path d="M18.8 6.6 21.4 9l-2.6 2.4M18.8 16.6 21.4 19l-2.6 2.4" />
      </g>
    </svg>
  );
}

// The four layouts, as arrows: one path, one that forks in two or in three, two side by side.
function ChainTypeIcon({ type }: { type: ChainType }) {
  const head = (x: number, y: number) => `M${x - 3} ${y - 3}L${x} ${y}L${x - 3} ${y + 3}`;
  const paths: Record<ChainType, string> = {
    single: `M4 14h20${head(24, 14)}`,
    split2: `M4 14h5M9 14c3.5 0 2.5-5 6-5h9M9 14c3.5 0 2.5 5 6 5h9${head(24, 9)}${head(24, 19)}`,
    split3: `M4 14h20M8 14c3.5 0 2.5-7 6-7h10M8 14c3.5 0 2.5 7 6 7h10${head(24, 7)}${head(24, 14)}${head(24, 21)}`,
    parallel: `M4 9.5h20M4 18.5h20${head(24, 9.5)}${head(24, 18.5)}`,
  };
  return (
    <svg viewBox="0 0 28 28" width="28" height="28" aria-hidden="true">
      <path d={paths[type]} fill="none" stroke="currentColor" strokeWidth="1.7" strokeLinecap="round" strokeLinejoin="round" />
    </svg>
  );
}
