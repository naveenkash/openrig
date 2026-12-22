// The timeline's ruler: bars, markers, the loop and the playhead's handle.
import { recRegionClass, recRulerStripClass } from '../ui/classes';
import { useRef, useState, type PointerEvent as ReactPointerEvent } from 'react';
import type { RecProject, RecRegion } from '../bridge/types';
import { beatSamples, rec, report } from '../state/recorder';
import { MIN_CLIP, type View } from './recView';

export const RULER_H = 38;

export function Ruler({ project, view, width, position }: { project: RecProject; view: View; width: number; position: number }) {
  const beat = beatSamples(project);
  const barPx = view.toX(beat * project.beatsPerBar);
  const [drag, setDragState] = useState<{ which: 'loop' | 'punch'; start: number; end: number } | null>(null);
  const dragRef = useRef(drag);
  const setDrag = (d: typeof drag) => {
    dragRef.current = d;
    setDragState(d);
  };
  const gesture = useRef<{
    which: 'loop' | 'punch';
    mode: 'new' | 'start' | 'end' | 'move';
    x0: number;
    orig: RecRegion;
    anchor: number;
    moved: boolean;
  } | null>(null);
  const scrubbing = useRef(false);

  const region = (which: 'loop' | 'punch') => (drag?.which === which ? { ...project[which], start: drag.start, end: drag.end } : project[which]);

  const down = (which: 'loop' | 'punch') => (e: ReactPointerEvent<HTMLDivElement>) => {
    if (e.button !== 0) return;
    const x = e.clientX - e.currentTarget.getBoundingClientRect().left;
    const r = project[which];
    const valid = r.end > r.start;
    const rs = view.toX(r.start);
    const re = view.toX(r.end);
    const mode = valid && Math.abs(x - rs) < 7 ? 'start' : valid && Math.abs(x - re) < 7 ? 'end' : valid && x > rs && x < re ? 'move' : 'new';
    e.currentTarget.setPointerCapture(e.pointerId);
    gesture.current = { which, mode, x0: x, orig: r, anchor: view.snap(view.toS(x), e.altKey), moved: false };
  };
  const move = (e: ReactPointerEvent<HTMLDivElement>) => {
    const g = gesture.current;
    if (!g) return;
    const x = e.clientX - e.currentTarget.getBoundingClientRect().left;
    if (Math.abs(x - g.x0) > 3) g.moved = true;
    if (!g.moved) return;
    const at = view.snap(view.toS(x), e.altKey);
    let start = g.orig.start;
    let end = g.orig.end;
    if (g.mode === 'new') {
      start = Math.min(g.anchor, at);
      end = Math.max(g.anchor, at);
    } else if (g.mode === 'start') start = Math.min(at, g.orig.end - view.grid);
    else if (g.mode === 'end') end = Math.max(at, g.orig.start + view.grid);
    else {
      const delta = Math.round(((x - g.x0) / view.pps) * view.sr);
      const shift = view.snap(g.orig.start + delta, e.altKey) - g.orig.start;
      start = Math.max(0, g.orig.start + shift);
      end = start + (g.orig.end - g.orig.start);
    }
    setDrag({ which: g.which, start: Math.max(0, start), end });
  };
  const up = () => {
    const g = gesture.current;
    gesture.current = null;
    if (!g) return;
    if (!g.moved) {
      // A click on the region turns it on or off.
      if (g.mode !== 'new') void rec.set({ [g.which]: { ...g.orig, on: !g.orig.on } }).then(report);
      return;
    }
    const r = dragRef.current && dragRef.current.which === g.which ? dragRef.current : null;
    if (!r || r.end - r.start < MIN_CLIP) {
      setDrag(null);
      return;
    }
    void rec.set({ [g.which]: { start: r.start, end: r.end, on: true } }).then((res) => {
      report(res);
      setDrag(null);
    });
  };

  const locate = (e: ReactPointerEvent<SVGSVGElement>) => {
    const x = e.clientX - e.currentTarget.getBoundingClientRect().left;
    void rec.transport('locate', view.snap(view.toS(x), true)).then(report);
  };

  const loop = region('loop');
  const punch = region('punch');
  return (
    <div className="sticky top-0 z-5 flex flex-col [border-bottom:1px_solid_#000] [background:linear-gradient(#1a1b1f,#131417)]" style={{ height: RULER_H }}>
      <div
        className="size-0 absolute top-10 -left-5 pointer-events-none z-2 [border-left:5px_solid_transparent] [border-right:5px_solid_transparent] [border-top:7px_solid_#f2f0ea] [filter:drop-shadow(0_1px_1px_rgba(0,0,0,0.8))]"
        style={{ transform: `translateX(${view.toX(position)}px)` }}
      />
      <div
        className={`${recRulerStripClass} is-loop`}
        title="Loop: drag to set, click it to turn it on or off"
        onPointerDown={down('loop')}
        onPointerMove={move}
        onPointerUp={up}
      >
        {loop.end > loop.start && (
          <div
            className={`${recRegionClass} is-loop ${loop.on ? 'is-on' : ''}`}
            style={{ left: view.toX(loop.start), width: view.toX(loop.end - loop.start) }}
          />
        )}
      </div>
      <svg
        className="block cursor-text"
        width={width}
        height={18}
        onPointerDown={(e) => {
          e.currentTarget.setPointerCapture(e.pointerId);
          scrubbing.current = true;
          locate(e);
        }}
        onPointerMove={(e) => scrubbing.current && locate(e)}
        onPointerUp={() => (scrubbing.current = false)}
      >
        <BarLines barPx={barPx} beatsPerBar={project.beatsPerBar} width={width} />
      </svg>
      <div
        className={`${recRulerStripClass} is-punch`}
        title="Punch in/out: drag to set, click it to turn it on or off"
        onPointerDown={down('punch')}
        onPointerMove={move}
        onPointerUp={up}
      >
        {punch.end > punch.start && (
          <div
            className={`${recRegionClass} is-punch ${punch.on ? 'is-on' : ''}`}
            style={{ left: view.toX(punch.start), width: view.toX(punch.end - punch.start) }}
          />
        )}
      </div>
    </div>
  );
}

// The lines and numbers of the bars, numbered less often when they are close together.
function BarLines({ barPx, beatsPerBar, width }: { barPx: number; beatsPerBar: number; width: number }) {
  const beatPx = barPx / beatsPerBar;
  let every = 1;
  while (barPx * every < 56) every *= 2;
  const bars = Math.ceil(width / barPx) + 1;
  return (
    <>
      {beatPx >= 10 &&
        Array.from({ length: bars * beatsPerBar }, (_, i) =>
          i % beatsPerBar === 0 ? null : <line key={`b${i}`} x1={i * beatPx} x2={i * beatPx} y1={13} y2={18} className="[stroke:#2e3138] [stroke-width:1]" />,
        )}
      {Array.from({ length: bars }, (_, b) => (
        <g key={b}>
          <line x1={b * barPx} x2={b * barPx} y1={b % every === 0 ? 2 : 10} y2={18} className="[stroke:#4a4e57] [stroke-width:1]" />
          {b % every === 0 && (
            <text x={b * barPx + 4} y={11} className="[fill:#9a9ea8] text-[10px] font-semibold tabular-nums">
              {b + 1}
            </text>
          )}
        </g>
      ))}
    </>
  );
}
