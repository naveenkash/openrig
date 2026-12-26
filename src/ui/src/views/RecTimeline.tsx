// The recorder's timeline: the track heads, the ruler with the loop and
// punch regions, and the lanes of clips.
import { recMiniClass, segBtnClass, segClass } from '../ui/classes';
import { useEffect, useLayoutEffect, useRef, useState, type CSSProperties, type ReactNode } from 'react';
import type { RecProject, RecTrack, RecorderStatus } from '../bridge/types';
import { beatSamples, rec, report, update, uploadFile, useRecorder, type RecTool } from '../state/recorder';
import { ClipView } from './RecClipView';
import { RULER_H, Ruler } from './RecRuler';
import { TrackHead } from './RecTrackHead';
import { HEAD_W, LANE_H, TRACK_COLORS, makeView, type View } from './recView';

export function Timeline({ project, status }: { project: RecProject; status: RecorderStatus | undefined }) {
  const { pxPerSecond, selection, tool } = useRecorder();
  const view = makeView(project, pxPerSecond);
  const scroller = useRef<HTMLDivElement>(null);
  const [visible, setVisible] = useState(800);
  const position = status?.position ?? 0;

  useLayoutEffect(() => {
    const el = scroller.current;
    if (!el) return;
    const ro = new ResizeObserver(() => setVisible(el.clientWidth - HEAD_W));
    ro.observe(el);
    return () => ro.disconnect();
  }, []);

  // Keep the playhead in sight as it moves: playing, rewound, or sent to a take that was just kept.
  const shownPosition = useRef<number | null>(null);
  useEffect(() => {
    const el = scroller.current;
    if (!el || position === shownPosition.current) return;
    shownPosition.current = position;
    const x = view.toX(position);
    if (x > el.scrollLeft + el.clientWidth - HEAD_W - 40 || x < el.scrollLeft) el.scrollLeft = Math.max(0, x - 80);
  }, [position, view]);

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
            className={`${recMiniClass} [&&]:px-0 ${project.settings.snap ? 'is-on' : ''}`}
            aria-pressed={project.settings.snap}
            aria-label="Snap"
            title="Snap edits to the beat grid (hold Alt to move freely)"
            onClick={() => void rec.set({ snap: !project.settings.snap })}
          >
            <SnapIcon />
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

function SnapIcon() {
  return (
    <svg className="block mx-auto" viewBox="0 0 16 16" width="13" height="13" fill="none" stroke="currentColor" strokeWidth="1.4" aria-hidden="true">
      <path d="M2.5 2.5h3.6v5.6a1.9 1.9 0 0 0 3.8 0V2.5h3.6v5.6a5.5 5.5 0 0 1-11 0zM2.5 5.4h3.6M9.9 5.4h3.6" />
    </svg>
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

// ------------------------------------------------------------- heads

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
