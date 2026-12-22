// The recorder's timeline: the track heads, the ruler with the loop and
// punch regions, and the lanes of clips.
import { recClipEdgeClass, recClipFadeClass, recMiniClass, recRegionClass, recRulerStripClass, segBtnClass, segClass } from '../ui/classes';
import { useEffect, useLayoutEffect, useRef, useState, type CSSProperties, type PointerEvent as ReactPointerEvent, type ReactNode } from 'react';
import type { FadeCurve, RecClip, RecProject, RecRegion, RecTrack, RecorderStatus } from '../bridge/types';
import { ContextMenu, type MenuItem } from '../components/ContextMenu';
import { beatSamples, fadeGain, peaksFor, rec, recorderStore, report, update, uploadFile, useRecorder, type RecTool } from '../state/recorder';
import { Dropdown } from '../components/Dropdown';

export const TRACK_COLORS = ['#d9a441', '#47b3a6', '#d4644f', '#5d8fdb', '#83b85c', '#a97fd6', '#e08c3e', '#d1709f'];
export const LANE_H = 46;
const RULER_H = 38;
export const HEAD_W = 188;
const MIN_CLIP = 64;

interface View {
  sr: number;
  pps: number; // pixels per second
  grid: number; // snap grid, samples
  toX: (samples: number) => number;
  toS: (x: number) => number;
  snap: (samples: number, free?: boolean) => number;
}

function makeView(project: RecProject, pps: number): View {
  const sr = project.sampleRate;
  const beat = beatSamples(project);
  const beatPx = (beat / sr) * pps;
  const bar = beat * project.beatsPerBar;
  const barPx = beatPx * project.beatsPerBar;
  // Beats when they're far enough apart to aim at, otherwise bars (or more).
  const grid = beatPx >= 14 ? beat : bar * Math.max(1, Math.ceil(14 / barPx));
  return {
    sr,
    pps,
    grid,
    toX: (s) => (s / sr) * pps,
    toS: (x) => Math.max(0, Math.round((x / pps) * sr)),
    snap: (s, free) => (project.settings.snap && !free ? Math.max(0, Math.round(s / grid) * grid) : Math.max(0, Math.round(s))),
  };
}

export function Timeline({ project, status }: { project: RecProject; status: RecorderStatus | undefined }) {
  const { pxPerSecond, selection, tool } = useRecorder();
  const view = makeView(project, pxPerSecond);
  const scroller = useRef<HTMLDivElement>(null);
  const [visible, setVisible] = useState(800);
  const position = status?.position ?? 0;
  const playing = status?.transport === 'playing';

  useLayoutEffect(() => {
    const el = scroller.current;
    if (!el) return;
    const ro = new ResizeObserver(() => setVisible(el.clientWidth - HEAD_W));
    ro.observe(el);
    return () => ro.disconnect();
  }, []);

  // Keep the playhead in sight while playing.
  useEffect(() => {
    const el = scroller.current;
    if (!el || !playing) return;
    const x = view.toX(position);
    if (x > el.scrollLeft + el.clientWidth - HEAD_W - 40 || x < el.scrollLeft) el.scrollLeft = Math.max(0, x - 80);
  }, [position, playing, view]);

  // ⌘/Ctrl + wheel zooms about the pointer.
  const pps = useRef(pxPerSecond);
  pps.current = pxPerSecond;
  useEffect(() => {
    const el = scroller.current;
    if (!el) return;
    const onWheel = (e: WheelEvent) => {
      if (!(e.ctrlKey || e.metaKey)) return;
      e.preventDefault();
      const mx = Math.max(0, e.clientX - el.getBoundingClientRect().left - HEAD_W);
      const seconds = (el.scrollLeft + mx) / pps.current;
      const next = Math.min(800, Math.max(4, pps.current * Math.exp(-e.deltaY * 0.003)));
      update({ pxPerSecond: next });
      requestAnimationFrame(() => (el.scrollLeft = Math.max(0, seconds * next - mx)));
    };
    el.addEventListener('wheel', onWheel, { passive: false });
    return () => el.removeEventListener('wheel', onWheel);
  }, []);

  // The take being recorded, drawn as it grows.
  const recStart = useRef<number | null>(null);
  if (status?.recording) {
    if (recStart.current === null || position < recStart.current) {
      const from = project.loop.on && recStart.current !== null ? project.loop.start : position;
      recStart.current = project.punch.on ? Math.max(project.punch.start, from) : from;
    }
  } else recStart.current = null;
  const takeEnd = project.punch.on ? Math.min(project.punch.end, position) : position;
  const take = recStart.current !== null && takeEnd > recStart.current ? { from: recStart.current, to: takeEnd } : null;

  const width = Math.max(view.toX(Math.max(project.length, position)) + 30 * pxPerSecond, visible);
  const barPx = view.toX(beatSamples(project) * project.beatsPerBar);
  const zoom = (factor: number) => update({ pxPerSecond: Math.min(800, Math.max(4, pxPerSecond * factor)) });

  return (
    <div className="flex-1 min-w-0 overflow-auto relative bg-[#0d0e10] [overscroll-behavior:contain]" ref={scroller}>
      <div
        className="grid relative min-h-full"
        style={
          {
            width: HEAD_W + width,
            gridTemplateColumns: `${HEAD_W}px ${width}px`,
            gridTemplateRows: `${RULER_H}px auto`,
            '--bar-px': `${barPx}px`,
            '--beat-px': `${barPx / project.beatsPerBar}px`,
          } as CSSProperties
        }
      >
        <div className="sticky top-0 left-0 z-6 flex items-center gap-5 py-0 px-8 [background:linear-gradient(#1d1f23,#16171a)] [border-right:1px_solid_#000] [border-bottom:1px_solid_#000] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.05)]">
          <ToolSwitch tool={tool} />
          <button
            type="button"
            className={`${recMiniClass} ${project.settings.snap ? 'is-on' : ''}`}
            aria-pressed={project.settings.snap}
            title="Snap edits to the beat grid (hold Alt to move freely)"
            onClick={() => void rec.set({ snap: !project.settings.snap })}
          >
            Snap
          </button>
          <button
            type="button"
            className={`${recMiniClass} ${project.settings.returnToStart ? 'is-on' : ''}`}
            aria-pressed={project.settings.returnToStart}
            aria-label="Return to start point"
            title="Return to start point: Stop goes back to where playback began"
            onClick={() => void rec.set({ returnToStart: !project.settings.returnToStart })}
          >
            ⇤
          </button>
          <button type="button" className={recMiniClass} aria-label="Zoom out" title="Zoom out (⌘ + scroll)" onClick={() => zoom(1 / 1.5)}>
            −
          </button>
          <button type="button" className={recMiniClass} aria-label="Zoom in" title="Zoom in (⌘ + scroll)" onClick={() => zoom(1.5)}>
            +
          </button>
        </div>
        <Ruler project={project} view={view} width={width} position={position} />
        <div className="sticky left-0 z-4 [border-right:1px_solid_#000] [box-shadow:4px_0_8px_-4px_rgba(0,0,0,0.7)]">
          {project.tracks.map((t, k) => (
            <TrackHead key={k} project={project} k={k} track={t} status={status} />
          ))}
        </div>
        <div className="relative">
          {project.loop.on && project.loop.end > project.loop.start && (
            <div
              className="absolute top-0 bottom-0 pointer-events-none z-1 bg-[rgba(77,255,142,0.045)] [border-left:1px_solid_rgba(77,255,142,0.4)] [border-right:1px_solid_rgba(77,255,142,0.4)]"
              style={{ left: view.toX(project.loop.start), width: view.toX(project.loop.end - project.loop.start) }}
            />
          )}
          {project.punch.on && project.punch.end > project.punch.start && (
            <div
              className="absolute top-0 bottom-0 pointer-events-none z-1 bg-[rgba(255,75,59,0.045)] [border-left:1px_dashed_rgba(255,75,59,0.5)] [border-right:1px_dashed_rgba(255,75,59,0.5)]"
              style={{ left: view.toX(project.punch.start), width: view.toX(project.punch.end - project.punch.start) }}
            />
          )}
          {project.tracks.map((t, k) => (
            <Lane key={k} project={project} k={k} track={t} view={view} selection={selection} tool={tool} position={position} take={t.arm ? take : null} />
          ))}
          <div
            className={`absolute top-0 bottom-0 left-0 w-1 -ml-0.5 bg-[#f2f0ea] [box-shadow:0_0_4px_rgba(255,255,255,0.35)] pointer-events-none z-3 [will-change:transform] [&.is-recording]:[background:#ff5a48] [&.is-recording]:[box-shadow:0_0_5px_rgba(255,90,72,0.7)] ${status?.recording ? 'is-recording' : ''}`}
            style={{ transform: `translateX(${view.toX(position)}px)` }}
          />
        </div>
      </div>
    </div>
  );
}

function ToolSwitch({ tool }: { tool: RecTool }) {
  const tools: [RecTool, string, ReactNode][] = [
    ['pointer', 'Select and move', <path key="p" d="M4 2.5v10l2.8-2.6 2 4 1.6-.8-2-3.9H12z" fill="currentColor" />],
    [
      'split',
      'Scissors: click a clip to split it',
      <g key="s" fill="none" stroke="currentColor" strokeWidth="1.4">
        <circle cx="4.5" cy="11.5" r="2" />
        <circle cx="11.5" cy="11.5" r="2" />
        <path d="M5.8 10 11 2.5M10.2 10 5 2.5" />
      </g>,
    ],
  ];
  return (
    <div className={`${segClass} is-inline recTools`} role="radiogroup" aria-label="Tool">
      {tools.map(([t, label, icon]) => (
        <button
          key={t}
          type="button"
          role="radio"
          aria-checked={tool === t}
          aria-label={label}
          title={label}
          className={`${segBtnClass} ${tool === t ? 'is-on' : ''}`}
          onClick={() => update({ tool: t })}
        >
          <svg viewBox="0 0 16 16" width="14" height="14" aria-hidden="true">
            {icon}
          </svg>
        </button>
      ))}
    </div>
  );
}

// ------------------------------------------------------------- ruler

function Ruler({ project, view, width, position }: { project: RecProject; view: View; width: number; position: number }) {
  const beat = beatSamples(project);
  const barPx = view.toX(beat * project.beatsPerBar);
  const beatPx = barPx / project.beatsPerBar;
  let every = 1;
  while (barPx * every < 56) every *= 2;
  const bars = Math.ceil(width / barPx) + 1;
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
        {beatPx >= 10 &&
          Array.from({ length: bars * project.beatsPerBar }, (_, i) =>
            i % project.beatsPerBar === 0 ? null : (
              <line key={`b${i}`} x1={i * beatPx} x2={i * beatPx} y1={13} y2={18} className="[stroke:#2e3138] [stroke-width:1]" />
            ),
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

// ------------------------------------------------------------- heads

function TrackHead({ project, k, track, status }: { project: RecProject; k: number; track: RecTrack; status: RecorderStatus | undefined }) {
  const selected = project.selected === k;
  const [editing, setEditing] = useState<string | null>(null);
  const frozen = status?.frozen[k] ?? 1;
  const peak = status?.peaks[k] ?? 0;
  const set = (change: Record<string, unknown>) => void rec.track(k, change).then(report);
  const commit = () => {
    if (editing !== null && editing.trim()) set({ name: editing.trim() });
    setEditing(null);
  };
  return (
    <div
      data-track-head
      className={`group/recHead relative flex items-center gap-7 py-0 pr-6 pl-0 [border-bottom:1px_solid_#000] cursor-default [background:linear-gradient(#202227,#1a1b1f)] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.045)] before:content-[''] before:self-stretch before:w-4 before:flex-none before:[background:var(--clip)] before:opacity-55 [&.is-selected]:[background:linear-gradient(#2b2d33,#232529)] [&.is-selected]:before:opacity-100 [&.is-selected]:before:[box-shadow:0_0_8px_var(--clip)] ${selected ? 'is-selected' : ''} ${track.arm ? 'is-armed' : ''}`}
      style={{ '--clip': TRACK_COLORS[k % TRACK_COLORS.length], height: LANE_H } as CSSProperties}
      onPointerDown={(e) => {
        if (!selected && !(e.target as Element).closest('button, select, input')) void rec.select(k).then(report);
      }}
    >
      <span className="flex-none w-14 text-center font-display text-[13px] font-bold text-faint group-[.is-selected]/recHead:text-ink">{k + 1}</span>
      <div className="flex-1 min-w-0 flex flex-col gap-4">
        {editing !== null ? (
          <input
            className="w-full h-17 py-0 px-4 [font:inherit] [&&]:text-[11.5px] text-ink [background:var(--well)] [border:1px_solid_#5a4511] rounded-[3px] [outline:none]"
            aria-label="Track name"
            autoFocus
            value={editing}
            maxLength={40}
            onChange={(e) => setEditing(e.target.value)}
            onBlur={commit}
            onKeyDown={(e) => {
              if (e.key === 'Enter') commit();
              if (e.key === 'Escape') setEditing(null);
              e.stopPropagation();
            }}
          />
        ) : (
          <span
            className="truncate text-[11.5px] font-semibold text-[#d8d4ca]"
            title={`${track.name} — double-click to rename. Rig: ${track.rigBypass ? 'off' : track.rigName}`}
            onDoubleClick={() => setEditing(track.name)}
          >
            {track.name}
          </span>
        )}
        <div className="flex items-center gap-3">
          <HeadButton
            kind="arm"
            on={track.arm}
            title={track.arm ? 'Armed: records when you press Record' : 'Arm for recording'}
            onClick={() => set({ arm: !track.arm })}
          >
            <circle cx="6" cy="6" r="3.2" fill="currentColor" />
          </HeadButton>
          <HeadButton kind="mute" on={track.mute} title="Mute" onClick={() => set({ mute: !track.mute })}>
            <text x="6" y="9.2" textAnchor="middle">
              M
            </text>
          </HeadButton>
          <HeadButton kind="solo" on={track.solo} title="Solo" onClick={() => set({ solo: !track.solo })}>
            <text x="6" y="9.2" textAnchor="middle">
              S
            </text>
          </HeadButton>
          <HeadButton
            kind="rig"
            on={!track.rigBypass}
            title={track.rigBypass ? 'Rig off: plays as recorded' : `Rig on: ${track.rigName}`}
            onClick={() => set({ rigBypass: !track.rigBypass })}
          >
            <rect x="2" y="3" width="8" height="6.5" rx="1" fill="none" stroke="currentColor" strokeWidth="1.2" />
            <circle cx="4.5" cy="7.3" r="0.9" fill="currentColor" />
            <circle cx="7.5" cy="7.3" r="0.9" fill="currentColor" />
          </HeadButton>
          <Dropdown
            className="h-18 ml-2 py-0 px-2 text-[10px] font-semibold text-muted cursor-pointer [background:var(--well)] [border:1px_solid_#000] rounded-[4px] [box-shadow:var(--recess)]"
            aria-label={`${track.name} input`}
            value={track.input}
            onChange={(e) => set({ input: e.target.value })}
          >
            <option value="left">In 1</option>
            <option value="right">In 2</option>
            <option value="stereo">1+2</option>
          </Dropdown>
        </div>
      </div>
      {!track.rigBypass && frozen < 1 && (
        <span className="absolute right-16 top-4 text-[9px] font-bold text-[#ffc44d] tabular-nums" title="Rendering the track with its rig">
          {Math.round(frozen * 100)}%
        </span>
      )}
      <HeadMeter peak={peak} />
    </div>
  );
}

function HeadButton({ kind, on, title, onClick, children }: { kind: string; on: boolean; title: string; onClick: () => void; children: ReactNode }) {
  return (
    <button
      type="button"
      data-kind={kind}
      className={`w-20 h-18 grid place-items-center p-0 cursor-pointer [border:1px_solid_#000] rounded-[4px] text-[#7c808a] [background:linear-gradient(#34373e,#25272c)] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.08)] text-[10px] font-extrabold [&_text]:[fill:currentColor] [&_text]:text-[9px] [&_text]:font-extrabold [&_text]:[font-family:Inter,sans-serif] [&&]:hover:text-[#c9ccd2] [&.is-arm]:text-[#8a3b35] [&.is-arm.is-on]:text-[#ff5a48] [&.is-arm.is-on]:[background:linear-gradient(#4e2421,#351816)] [&.is-arm.is-on]:[box-shadow:inset_0_1px_0_rgba(255,255,255,0.08),0_0_6px_rgba(255,75,59,0.45)] [&.is-mute.is-on]:text-[#1d1606] [&.is-mute.is-on]:[background:linear-gradient(#ffd36e,#e0a62a)] [&.is-solo.is-on]:text-[#06180d] [&.is-solo.is-on]:[background:linear-gradient(#7dffaf,#2fbf6a)] [&&]:[&.is-rig.is-on]:text-[#ffc44d] is-${kind} ${on ? 'is-on' : ''}`}
      aria-pressed={on}
      aria-label={title}
      title={title}
      onClick={onClick}
    >
      <svg viewBox="0 0 12 12" width="12" height="12" aria-hidden="true">
        {children}
      </svg>
    </button>
  );
}

function HeadMeter({ peak }: { peak: number }) {
  const db = peak > 0 ? 20 * Math.log10(peak) : -100;
  const pct = Math.max(0, Math.min(100, ((db + 60) / 66) * 100));
  return (
    <div
      className="flex-none w-5 h-34 rounded-[2px] bg-[#050506] overflow-hidden flex items-end [box-shadow:inset_0_1px_2px_#000] [&_span]:w-full [&_span]:[background:linear-gradient(0deg,#1f8f48,#5fd474_70%,#e8c547)] [&_span]:[transition:height_0.05s_linear] [&_span.is-clip]:[background:var(--danger)]"
      aria-hidden="true"
    >
      <span className={db > -0.1 ? 'is-clip' : ''} style={{ height: `${pct}%` }} />
    </div>
  );
}

// ------------------------------------------------------------- lanes

function Lane({
  project,
  k,
  track,
  view,
  selection,
  tool,
  position,
  take,
}: {
  project: RecProject;
  k: number;
  track: RecTrack;
  view: View;
  selection: number[];
  tool: RecTool;
  position: number;
  take: { from: number; to: number } | null;
}) {
  const [dropping, setDropping] = useState(false);
  return (
    <div
      data-lane
      className={`relative [border-bottom:1px_solid_#050506] bg-[#111215] [background-image:repeating-linear-gradient(90deg,rgba(255,255,255,0.075)_0_1px,transparent_1px_var(--bar-px)),repeating-linear-gradient(90deg,rgba(255,255,255,0.028)_0_1px,transparent_1px_var(--beat-px)),linear-gradient(rgba(255,255,255,0.018),rgba(0,0,0,0.12))] [&.is-even]:bg-[#0f1013] [&.is-selected]:bg-[#16171b] [&.is-drop]:[box-shadow:inset_0_0_0_2px_rgba(242,193,78,0.65)] [&&]:[&.is-drop]:bg-[rgba(242,193,78,0.06)] ${k % 2 ? 'is-even' : ''} ${project.selected === k ? 'is-selected' : ''} ${dropping ? 'is-drop' : ''}`}
      style={{ height: LANE_H, '--clip': TRACK_COLORS[k % TRACK_COLORS.length] } as CSSProperties}
      onPointerDown={(e) => {
        if (e.target !== e.currentTarget) return;
        update({ selection: [] });
        if (project.selected !== k) void rec.select(k).then(report);
      }}
      onDragOver={(e) => {
        if (!e.dataTransfer.types.includes('Files')) return;
        e.preventDefault();
        e.dataTransfer.dropEffect = 'copy';
        setDropping(true);
      }}
      onDragLeave={() => setDropping(false)}
      onDrop={(e) => {
        e.preventDefault();
        setDropping(false);
        const file = e.dataTransfer.files[0];
        if (!file) return;
        const at = view.snap(view.toS(e.clientX - e.currentTarget.getBoundingClientRect().left), e.altKey);
        void uploadFile(file, k, at).then((error) => error && report({ ok: false, error }));
      }}
    >
      {track.clips.map((c) => (
        <ClipView key={c.id} project={project} k={k} clip={c} view={view} selected={selection.includes(c.id)} tool={tool} position={position} />
      ))}
      {take && (
        <div
          className="absolute top-2 bottom-2 z-2 rounded-[4px] pointer-events-none [background:repeating-linear-gradient(135deg,rgba(255,75,59,0.45)_0_6px,rgba(255,75,59,0.3)_6px_12px)] [box-shadow:inset_0_0_0_1px_rgba(255,110,95,0.8)]"
          style={{ left: view.toX(take.from), width: view.toX(take.to - take.from) }}
        />
      )}
    </div>
  );
}

type DragMode = 'move' | 'trimStart' | 'trimEnd' | 'fadeIn' | 'fadeOut' | 'gain';

// Clip gain is drawn as a line: +12 dB at the top, -60 dB at the bottom.
const gainToY = (db: number, h: number) => 5 + ((12 - db) / 72) * (h - 10);

function ClipView({
  project,
  k,
  clip,
  view,
  selected,
  tool,
  position,
}: {
  project: RecProject;
  k: number;
  clip: RecClip;
  view: View;
  selected: boolean;
  tool: RecTool;
  position: number;
}) {
  const [preview, setPreviewState] = useState<(Partial<RecClip> & { track?: number }) | null>(null);
  const previewRef = useRef(preview);
  const setPreview = (p: typeof preview) => {
    previewRef.current = p;
    setPreviewState(p);
  };
  const [menu, setMenu] = useState<{ x: number; y: number } | null>(null);
  const drag = useRef<{ mode: DragMode; x0: number; y0: number; moved: boolean } | null>(null);
  // The edit has landed when the clip itself changes (not just the project).
  const shape = `${clip.start}/${clip.offset}/${clip.length}/${clip.gainDb}/${clip.fadeIn}/${clip.fadeOut}/${clip.curve}`;
  useEffect(() => {
    if (!drag.current) setPreview(null);
  }, [shape]);

  const c = { ...clip, ...preview };
  const track = preview?.track ?? k;
  const h = LANE_H - 4;
  const left = view.toX(c.start);
  const width = Math.max(2, view.toX(c.length));
  const sourceLength = project.sources[clip.source]?.length ?? clip.offset + clip.length;
  const name = project.sources[clip.source]?.name ?? '';
  const color = TRACK_COLORS[track % TRACK_COLORS.length];

  const select = (additive: boolean) => {
    const selection = currentSelection();
    if (additive) update({ selection: selection.includes(clip.id) ? selection.filter((id) => id !== clip.id) : [...selection, clip.id] });
    else if (!selection.includes(clip.id)) update({ selection: [clip.id] });
  };

  const onDown = (e: ReactPointerEvent<HTMLDivElement>) => {
    if (e.button !== 0) return;
    e.stopPropagation();
    const rect = e.currentTarget.getBoundingClientRect();
    if (tool === 'split') {
      const at = view.snap(clip.start + view.toS(e.clientX - rect.left), e.altKey);
      void rec.edit('split', { clip: clip.id, at }).then(report);
      return;
    }
    select(e.shiftKey || e.metaKey);
    if (project.selected !== k) void rec.select(k);
    const handle = (e.target as HTMLElement).dataset.handle as DragMode | undefined;
    drag.current = { mode: handle ?? 'move', x0: e.clientX, y0: e.clientY, moved: false };
    e.currentTarget.setPointerCapture(e.pointerId);
  };

  const onMove = (e: ReactPointerEvent<HTMLDivElement>) => {
    const d = drag.current;
    if (!d) return;
    const dx = e.clientX - d.x0;
    const dy = e.clientY - d.y0;
    if (!d.moved && Math.abs(dx) < 3 && Math.abs(dy) < 3) return;
    d.moved = true;
    const ds = Math.round((dx / view.pps) * view.sr);
    const free = e.altKey;
    const end = clip.start + clip.length;
    switch (d.mode) {
      case 'move': {
        const to = Math.min(project.tracks.length - 1, Math.max(0, k + Math.round(dy / LANE_H)));
        setPreview({ start: view.snap(clip.start + ds, free), track: to });
        break;
      }
      case 'trimStart': {
        const start = Math.min(Math.max(view.snap(clip.start + ds, free), clip.start - clip.offset, 0), end - MIN_CLIP);
        setPreview({ start, offset: clip.offset + (start - clip.start), length: end - start });
        break;
      }
      case 'trimEnd': {
        const e2 = Math.max(Math.min(view.snap(end + ds, free), clip.start + (sourceLength - clip.offset)), clip.start + MIN_CLIP);
        setPreview({ length: e2 - clip.start });
        break;
      }
      case 'fadeIn':
        setPreview({ fadeIn: Math.min(Math.max(0, clip.fadeIn + ds), clip.length - clip.fadeOut) });
        break;
      case 'fadeOut':
        setPreview({ fadeOut: Math.min(Math.max(0, clip.fadeOut - ds), clip.length - clip.fadeIn) });
        break;
      case 'gain': {
        const perPx = 72 / (h - 10);
        const db = Math.min(12, Math.max(-60, clip.gainDb - dy * perPx * (e.shiftKey ? 0.2 : 1)));
        setPreview({ gainDb: Math.round(db * 10) / 10 });
        break;
      }
    }
  };

  const onUp = () => {
    const d = drag.current;
    drag.current = null;
    const preview = previewRef.current;
    if (!d?.moved || !preview) return;
    const done = (r: { ok: boolean; error?: string }) => {
      report(r);
      // On success the new clip normally arrives first; this catches edits
      // that changed nothing.
      if (!r.ok) setPreview(null);
      else window.setTimeout(() => !drag.current && setPreview(null), 250);
    };
    const id = clip.id;
    if (d.mode === 'move') void rec.edit('move', { clip: id, track: preview.track ?? k, start: preview.start ?? clip.start }).then(done);
    else if (d.mode === 'trimStart') void rec.edit('trim', { clip: id, start: preview.start }).then(done);
    else if (d.mode === 'trimEnd') void rec.edit('trim', { clip: id, end: clip.start + (preview.length ?? clip.length) }).then(done);
    else if (d.mode === 'fadeIn') void rec.edit('fades', { clip: id, fadeIn: preview.fadeIn }).then(done);
    else if (d.mode === 'fadeOut') void rec.edit('fades', { clip: id, fadeOut: preview.fadeOut }).then(done);
    else void rec.edit('gain', { clip: id, db: preview.gainDb }).then(done);
  };

  const inside = position > clip.start && position < clip.start + clip.length;
  const ids = () => (currentSelection().includes(clip.id) ? currentSelection() : [clip.id]);
  const curves: [FadeCurve, string][] = [
    ['linear', 'Linear'],
    ['smooth', 'Smooth'],
    ['fast', 'Fast'],
    ['slow', 'Slow'],
  ];
  const items: MenuItem[] = [
    { label: 'Split at Playhead', action: () => void rec.edit('split', { clip: clip.id, at: position }).then(report), disabled: !inside },
    { label: 'Duplicate', action: () => void rec.edit('duplicate', { clip: clip.id }).then(report) },
    { label: 'Copy', action: () => void rec.edit('copy', { clips: ids() }).then(report) },
    { label: 'Cut', action: () => void rec.edit('cut', { clips: ids() }).then(report) },
    { label: 'Paste at Playhead', action: () => void rec.edit('paste', { track: k, at: position }).then(report), disabled: !project.hasClipboard },
    ...curves.map(([curve, label]) => ({
      label: `${clip.curve === curve ? '✓ ' : ''}Fade Shape: ${label}`,
      action: () => void rec.edit('fades', { clip: clip.id, curve }).then(report),
    })),
    {
      label: 'Remove Fades',
      action: () => void rec.edit('fades', { clip: clip.id, fadeIn: 0, fadeOut: 0 }).then(report),
      disabled: !clip.fadeIn && !clip.fadeOut,
    },
    { label: 'Reset Gain', action: () => void rec.edit('gain', { clip: clip.id, db: 0 }).then(report), disabled: clip.gainDb === 0 },
    { label: 'Delete', action: () => void rec.edit('delete', { clips: ids() }).then(report), danger: true },
  ];

  const fadeInPx = view.toX(c.fadeIn);
  const fadeOutPx = view.toX(c.fadeOut);
  const gainY = gainToY(c.gainDb, h);
  const fadePath = (fromX: number, w: number, rising: boolean) => {
    if (w < 1) return '';
    const pts = Array.from({ length: 13 }, (_, i) => {
      const t = i / 12;
      const g = fadeGain(c.curve, rising ? t : 1 - t);
      return `${(fromX + t * w).toFixed(1)},${(h - g * (h - 2)).toFixed(1)}`;
    });
    return `M${fromX},0 L${pts.join(' L')} L${fromX + w},0 Z`;
  };

  return (
    <div
      data-clip
      className={`group/recClip absolute top-2 bottom-2 z-2 overflow-hidden rounded-[4px] cursor-grab [touch-action:none] [background:linear-gradient(color-mix(in_srgb,var(--clip)_62%,#000),color-mix(in_srgb,var(--clip)_38%,#000))] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.22),inset_0_0_0_1px_rgba(0,0,0,0.35),0_1px_2px_rgba(0,0,0,0.6)] active:cursor-grabbing [&.is-selected]:[box-shadow:inset_0_0_0_1.5px_#f6f3ea,inset_0_1px_0_rgba(255,255,255,0.3),0_0_0_1px_#000,0_0_10px_color-mix(in_srgb,var(--clip)_60%,transparent)] [&.is-lifted]:opacity-80 [&.is-lifted]:z-5 [&&]:[&.is-lifted]:[box-shadow:0_6px_14px_rgba(0,0,0,0.6),inset_0_0_0_1.5px_#f6f3ea] [&.is-cutting]:cursor-col-resize ${selected ? 'is-selected' : ''} ${preview?.track !== undefined && preview.track !== k ? 'is-lifted' : ''} ${tool === 'split' ? 'is-cutting' : ''}`}
      style={{ left, width, transform: track !== k ? `translateY(${(track - k) * LANE_H}px)` : undefined, '--clip': color } as CSSProperties}
      onPointerDown={onDown}
      onPointerMove={onMove}
      onPointerUp={onUp}
      onContextMenu={(e) => {
        e.preventDefault();
        e.stopPropagation();
        select(false);
        setMenu({ x: e.clientX, y: e.clientY });
      }}
      aria-label={`${name}, ${(c.length / view.sr).toFixed(2)} s`}
    >
      <Waveform source={clip.source} offset={c.offset} length={c.length} width={width} height={h} gainDb={c.gainDb} />
      <svg
        className="absolute inset-0 pointer-events-none [&_path]:[fill:rgba(0,0,0,0.45)] [&_path]:[stroke:rgba(255,255,255,0.55)] [&_path]:[stroke-width:1]"
        width={width}
        height={h}
        aria-hidden="true"
      >
        <path d={fadePath(0, fadeInPx, true)} />
        <path d={fadePath(width - fadeOutPx, fadeOutPx, false)} />
      </svg>
      <span className="truncate absolute left-6 top-2 right-6 pointer-events-none text-[10px] font-semibold text-[rgba(255,255,255,0.92)] [text-shadow:0_1px_1px_rgba(0,0,0,0.8)] [&_b]:font-bold [&_b]:text-[#ffe3a3]">
        {name}
        {c.gainDb !== 0 && (
          <b>
            {' '}
            {c.gainDb > 0 ? '+' : ''}
            {c.gainDb.toFixed(1)} dB
          </b>
        )}
      </span>
      {width > 24 && (
        <>
          <i
            data-handle="gain"
            className="absolute left-0 right-0 h-6 cursor-ns-resize after:content-[''] after:absolute after:left-0 after:right-0 after:top-2.5 after:h-1 after:[background:rgba(255,255,255,0)] [&&]:group-hover/recClip:after:[background:rgba(255,236,190,0.55)] group-[.is-selected]/recClip:after:[background:rgba(255,236,190,0.55)]"
            style={{ top: gainY - 3 }}
            title="Clip gain: drag up or down"
          />
          <i data-handle="fadeIn" className={`${recClipFadeClass} is-in`} style={{ left: Math.min(fadeInPx, width - 8) }} title="Fade in" />
          <i data-handle="fadeOut" className={`${recClipFadeClass} is-out`} style={{ right: Math.min(fadeOutPx, width - 8) }} title="Fade out" />
        </>
      )}
      <i data-handle="trimStart" className={`${recClipEdgeClass} is-start`} title="Crop the start" />
      <i data-handle="trimEnd" className={`${recClipEdgeClass} is-end`} title="Crop the end" />
      {menu && <ContextMenu x={menu.x} y={menu.y} items={items} onClose={() => setMenu(null)} />}
    </div>
  );
}

const currentSelection = () => recorderStore().selection;

// The clip's slice of its source's overview, scaled by its gain.
function Waveform({
  source,
  offset,
  length,
  width,
  height,
  gainDb,
}: {
  source: string;
  offset: number;
  length: number;
  width: number;
  height: number;
  gainDb: number;
}) {
  const ref = useRef<HTMLCanvasElement>(null);
  const { peaksVersion } = useRecorder();
  const w = Math.min(4096, Math.max(1, Math.round(width)));
  useEffect(() => {
    const canvas = ref.current;
    const peaks = peaksFor(source);
    if (!canvas || !peaks) return;
    const ctx = canvas.getContext('2d');
    if (!ctx) return;
    ctx.clearRect(0, 0, w, height);
    ctx.fillStyle = 'rgba(255, 255, 255, 0.82)';
    const mid = height / 2;
    const scale = Math.sqrt(10 ** (gainDb / 20)); // the overview is square-rooted
    const per = length / w;
    for (let x = 0; x < w; ++x) {
      const from = Math.floor((offset + x * per) / peaks.step);
      const to = Math.max(from + 1, Math.ceil((offset + (x + 1) * per) / peaks.step));
      let v = 0;
      for (let i = from; i < to && i < peaks.data.length; ++i) v = Math.max(v, peaks.data[i]!);
      const amp = Math.min(1, (v / 255) * scale) * (mid - 3);
      if (amp > 0.2) ctx.fillRect(x, mid - amp, 1, amp * 2);
    }
  }, [source, offset, length, w, height, gainDb, peaksVersion]);
  return <canvas ref={ref} className="size-full absolute inset-0 pointer-events-none opacity-85 [mix-blend-mode:screen]" width={w} height={height} />;
}
