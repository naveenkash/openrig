// A clip on the timeline: its waveform, and dragging, trimming and fading it.
import { recClipEdgeClass, recClipFadeClass } from '../ui/classes';
import { useEffect, useRef, useState, type CSSProperties, type PointerEvent as ReactPointerEvent } from 'react';
import type { FadeCurve, RecClip, RecProject } from '../bridge/types';
import { ContextMenu, type MenuItem } from '../components/ContextMenu';
import { fadeGain, peaksFor, rec, recorderStore, report, update, useRecorder, type RecTool } from '../state/recorder';
import { LANE_H, MIN_CLIP, TRACK_COLORS, type View } from './recView';

type DragMode = 'move' | 'trimStart' | 'trimEnd' | 'fadeIn' | 'fadeOut' | 'gain';

// Clip gain is drawn as a line: +12 dB at the top, -60 dB at the bottom.
const gainToY = (db: number, h: number) => 5 + ((12 - db) / 72) * (h - 10);

type Preview = Partial<RecClip> & { track?: number };

const CLIP_H = LANE_H - 4;

interface Drag {
  clip: RecClip;
  view: View;
  sourceLength: number;
  dx: number;
  dy: number;
  k: number;
  tracks: number;
  free: boolean; // don't snap
  fine: boolean;
}

// What a clip becomes when one of its handles, or the clip itself, is dragged this far.
function dragged(mode: DragMode, { clip, view, sourceLength, dx, dy, k, tracks, free, fine }: Drag): Preview {
  const ds = Math.round((dx / view.pps) * view.sr);
  const end = clip.start + clip.length;
  switch (mode) {
    case 'move': {
      const to = Math.min(tracks - 1, Math.max(0, k + Math.round(dy / LANE_H)));
      return { start: view.snap(clip.start + ds, free), track: to };
    }
    case 'trimStart': {
      const start = Math.min(Math.max(view.snap(clip.start + ds, free), clip.start - clip.offset, 0), end - MIN_CLIP);
      return { start, offset: clip.offset + (start - clip.start), length: end - start };
    }
    case 'trimEnd': {
      const e2 = Math.max(Math.min(view.snap(end + ds, free), clip.start + (sourceLength - clip.offset)), clip.start + MIN_CLIP);
      return { length: e2 - clip.start };
    }
    case 'fadeIn':
      return { fadeIn: Math.min(Math.max(0, clip.fadeIn + ds), clip.length - clip.fadeOut) };
    case 'fadeOut':
      return { fadeOut: Math.min(Math.max(0, clip.fadeOut - ds), clip.length - clip.fadeIn) };
    case 'gain': {
      const perPx = 72 / (CLIP_H - 10);
      const db = Math.min(12, Math.max(-60, clip.gainDb - dy * perPx * (fine ? 0.2 : 1)));
      return { gainDb: Math.round(db * 10) / 10 };
    }
  }
}

function clipMenu(clip: RecClip, k: number, position: number, canPaste: boolean): MenuItem[] {
  const inside = position > clip.start && position < clip.start + clip.length;
  const ids = () => (currentSelection().includes(clip.id) ? currentSelection() : [clip.id]);
  const curves: [FadeCurve, string][] = [
    ['linear', 'Linear'],
    ['smooth', 'Smooth'],
    ['fast', 'Fast'],
    ['slow', 'Slow'],
  ];
  return [
    { label: 'Split at Playhead', action: () => void rec.edit('split', { clip: clip.id, at: position }).then(report), disabled: !inside },
    { label: 'Duplicate', action: () => void rec.edit('duplicate', { clip: clip.id }).then(report) },
    { label: 'Copy', action: () => void rec.edit('copy', { clips: ids() }).then(report) },
    { label: 'Cut', action: () => void rec.edit('cut', { clips: ids() }).then(report) },
    { label: 'Paste at Playhead', action: () => void rec.edit('paste', { track: k, at: position }).then(report), disabled: !canPaste },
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
}

function fadePath(curve: FadeCurve, fromX: number, w: number, rising: boolean): string {
  if (w < 1) return '';
  const pts = Array.from({ length: 13 }, (_, i) => {
    const t = i / 12;
    const g = fadeGain(curve, rising ? t : 1 - t);
    return `${(fromX + t * w).toFixed(1)},${(CLIP_H - g * (CLIP_H - 2)).toFixed(1)}`;
  });
  return `M${fromX},0 L${pts.join(' L')} L${fromX + w},0 Z`;
}

export function ClipView({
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
  const [preview, setPreviewState] = useState<Preview | null>(null);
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
    setPreview(dragged(d.mode, { clip, view, sourceLength, dx, dy, k, tracks: project.tracks.length, free: e.altKey, fine: e.shiftKey }));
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

  const fadeInPx = view.toX(c.fadeIn);
  const fadeOutPx = view.toX(c.fadeOut);
  const gainY = gainToY(c.gainDb, CLIP_H);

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
      <Waveform source={clip.source} offset={c.offset} length={c.length} width={width} height={CLIP_H} gainDb={c.gainDb} />
      <svg
        className="absolute inset-0 pointer-events-none [&_path]:[fill:rgba(0,0,0,0.45)] [&_path]:[stroke:rgba(255,255,255,0.55)] [&_path]:[stroke-width:1]"
        width={width}
        height={CLIP_H}
        aria-hidden="true"
      >
        <path d={fadePath(c.curve, 0, fadeInPx, true)} />
        <path d={fadePath(c.curve, width - fadeOutPx, fadeOutPx, false)} />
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
      {menu && <ContextMenu x={menu.x} y={menu.y} items={clipMenu(clip, k, position, project.hasClipboard)} onClose={() => setMenu(null)} />}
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
