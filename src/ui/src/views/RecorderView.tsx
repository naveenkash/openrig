// The 8-track recorder (F22; the reference app manual §4.1.1), shown in place of
// the chain in Recorder mode, under the selected track's rig.
//
// Top: the project menu, undo, punch and the count-in. Left: each track's head
// (arm, mute, solo, rig on/off, input). Middle: the timeline, with the loop
// (green) and punch (red) regions on the ruler, and the clips. Right: the
// selected track's EQ, pan and volume. The transport, counter, speed, pitch and
// metronome are in the Bottom Bar (RecorderBar.tsx, TempoControl.tsx).
//
// Clips: drag to move (to another track too), drag the bottom corners to
// crop, the top corners for fades, the line for gain. Right-click for more.
import { fieldClass, loopMeterClass, metronomeBeatClass, metronomeBeatsClass, recGroupClass, recorderClass } from '../ui/classes';
import { useState, type CSSProperties, type ReactNode } from 'react';
import { backend } from '../bridge/backend';
import type { ParamInfo, RecProject, RecorderStatus } from '../bridge/types';
import { ContextMenu, type MenuItem } from '../components/ContextMenu';
import { Led } from '../components/Controls';
import { Fader } from '../components/Fader';
import { Knob } from '../components/Knob';
import { Confirm } from '../components/Modal';
import { useMeters } from '../state/meters';
import { rec, report, useRecorder } from '../state/recorder';
import { Timeline } from './RecTimeline';
import { TRACK_COLORS } from './recView';
import { Dropdown } from '../components/Dropdown';
import { onRecorderKeys } from './recorderKeys';

const param = (id: string, name: string, min: number, max: number, value: number, unit: string, def = 0, skew = 0): ParamInfo => ({
  id,
  name,
  min,
  max,
  default: def,
  value,
  unit,
  kind: 'continuous',
  skew,
});

export function RecorderView() {
  const { project, startError } = useRecorder();
  const status = useMeters().recorder;
  if (!project) return <section className={`recorder ${recorderClass} is-loading`}>{startError || 'Starting the recorder…'}</section>;

  return (
    <section className={`recorder ${recorderClass}`} tabIndex={-1} aria-label="Recorder" onKeyDown={(e) => onRecorderKeys(e, project, status)}>
      <RecorderTop project={project} status={status} />
      {!project.rateOk && (
        <div
          className="py-6 px-14 text-[11.5px] text-[#ffd98a] [border-bottom:1px_solid_#000] [background:linear-gradient(rgba(255,196,77,0.16),rgba(255,196,77,0.08))]"
          role="alert"
        >
          This project is at {(project.sampleRate / 1000).toFixed(1)} kHz but the audio device runs at {(project.deviceRate / 1000).toFixed(1)} kHz. Set the
          device to {(project.sampleRate / 1000).toFixed(1)} kHz in the audio settings to play it.
        </div>
      )}
      <div className="flex-1 flex min-h-0">
        <Timeline project={project} status={status} />
        <TrackStrip project={project} status={status} />
      </div>
    </section>
  );
}

// ------------------------------------------------------------- top row

function RecorderTop({ project, status }: { project: RecProject; status: RecorderStatus | undefined }) {
  const playing = status?.transport === 'playing';
  const counting = status?.transport === 'countIn';
  return (
    <div className="flex-none flex items-center gap-9 h-44 py-0 px-10 [border-bottom:1px_solid_#000] overflow-hidden bg-[#24262b] [background-image:linear-gradient(180deg,rgba(255,255,255,0.07),rgba(255,255,255,0)_30%,rgba(0,0,0,0.28))] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.12),0_2px_6px_rgba(0,0,0,0.5)] relative z-4">
      <ProjectMenu project={project} position={status?.position ?? 0} />
      <div className={recGroupClass}>
        <IconButton label={project.canUndo ? `Undo ${project.undoLabel}` : 'Undo'} disabled={!project.canUndo} onClick={() => void rec.undo().then(report)}>
          <path d="M6 3 2.5 6.5 6 10M3 6.5h6.5a3.5 3.5 0 0 1 0 7H7" />
        </IconButton>
        <IconButton label={project.canRedo ? `Redo ${project.redoLabel}` : 'Redo'} disabled={!project.canRedo} onClick={() => void rec.redo().then(report)}>
          <path d="M10 3l3.5 3.5L10 10M13 6.5H6.5a3.5 3.5 0 0 0 0 7H9" />
        </IconButton>
      </div>
      <div className={recGroupClass}>
        <Toggle
          on={project.punch.on}
          disabled={project.punch.end <= project.punch.start}
          tone="red"
          title="Punch in/out (drag on the ruler's bottom strip to set it)"
          onClick={() => void rec.set({ punch: { ...project.punch, on: !project.punch.on } })}
        >
          Punch
        </Toggle>
      </div>
      <div
        className={`${recGroupClass} recMetro ml-auto py-5 px-9 rounded-[8px] bg-[rgba(0,0,0,0.25)] [box-shadow:inset_0_1px_3px_rgba(0,0,0,0.7),0_1px_0_rgba(255,255,255,0.06)]`}
      >
        <div className={metronomeBeatsClass} aria-hidden="true">
          {Array.from({ length: Math.min(project.beatsPerBar, 7) }, (_, i) => (
            <span
              key={`${i}-${status?.beatCount ?? 0}`}
              className={`${metronomeBeatClass} ${i === 0 ? 'is-down' : ''} ${(playing || counting) && status?.beat === i ? 'is-lit' : ''}`}
            />
          ))}
        </div>
        <Dropdown
          className={fieldClass}
          aria-label="Count-in"
          title="Count-in before recording"
          value={project.settings.countInBars}
          onChange={(e) => void rec.set({ countInBars: Number(e.target.value) })}
        >
          <option value={0}>Count off</option>
          <option value={1}>Count 1</option>
          <option value={2}>Count 2</option>
        </Dropdown>
        <span className="font-display text-[11px] font-bold tracking-[0.12em] uppercase text-muted">Click</span>
        <Knob
          param={param('rec.click', 'Click', 0, 100, project.settings.metronomeVolume * 100, '%', 50)}
          onChange={(v) => void rec.set({ metronomeVolume: v / 100 })}
          look="flat"
          size={24}
          hideLabel
        />
      </div>
    </div>
  );
}

function ProjectMenu({ project, position }: { project: RecProject; position: number }) {
  const [menu, setMenu] = useState<{ x: number; y: number } | null>(null);
  const [confirmNew, setConfirmNew] = useState(false);
  const bounce = (format: string, bits: number) => void backend.invoke('recorderBounce', { format, bits }).then(report);
  const items: MenuItem[] = [
    { label: 'New Project', action: () => (project.modified ? setConfirmNew(true) : void backend.invoke('recorderNew')) },
    { label: 'Open Project…', action: () => void backend.invoke('recorderOpen').then(report) },
    { label: 'Save Project', action: () => void backend.invoke('recorderSave').then(report) },
    { label: 'Save Project As…', action: () => void backend.invoke('recorderSave', { as: true }).then(report) },
    {
      label: `Import Audio to ${project.tracks[project.selected]?.name ?? 'Track'}…`,
      action: () => void backend.invoke('recorderImport', { track: project.selected, at: position }).then(report),
    },
    { label: 'Bounce Mix: WAV 24-bit…', action: () => bounce('wav', 24) },
    { label: 'Bounce Mix: WAV 16-bit…', action: () => bounce('wav', 16) },
    { label: 'Bounce Mix: WAV 32-bit float…', action: () => bounce('wav', 32) },
    { label: 'Bounce Mix: AIFF 24-bit…', action: () => bounce('aiff', 24) },
  ];
  return (
    <>
      <button
        type="button"
        className="[flex:0_1_200px] flex items-center gap-8 h-36 min-w-110 py-0 px-10 cursor-pointer [border:1px_solid_#000] rounded-[7px] text-ink text-left [background:linear-gradient(#17181b,#101114)] [box-shadow:inset_0_1px_3px_rgba(0,0,0,0.8),0_1px_0_rgba(255,255,255,0.07)] hover:[background:linear-gradient(#1c1d21,#131418)] [&_svg]:flex-none [&_svg]:text-muted"
        title={project.saved ? project.folder : 'Not saved yet'}
        aria-haspopup="menu"
        onClick={(e) => {
          const r = e.currentTarget.getBoundingClientRect();
          setMenu({ x: r.left, y: r.bottom + 4 });
        }}
      >
        <span className="hidden">Project</span>
        <span className="truncate flex-1 min-w-0 flex items-center gap-6 font-display text-[15px] font-bold tracking-[0.06em]">
          {project.name}
          {project.modified && (
            <span className="size-6 flex-none rounded-[50%] bg-[#ffc44d] [box-shadow:0_0_5px_rgba(255,196,77,0.8)]" title="Unsaved changes" />
          )}
        </span>
        <svg viewBox="0 0 10 6" width="10" height="6" aria-hidden="true">
          <path d="M1 1l4 4 4-4" fill="none" stroke="currentColor" strokeWidth="1.5" />
        </svg>
      </button>
      {menu && <ContextMenu x={menu.x} y={menu.y} items={items} onClose={() => setMenu(null)} />}
      {confirmNew && (
        <Confirm
          title="Start a new project?"
          message="This project has changes that aren't saved. They'll be lost."
          confirmLabel="Discard and start new"
          danger
          onConfirm={() => void backend.invoke('recorderNew')}
          onClose={() => setConfirmNew(false)}
        />
      )}
    </>
  );
}

function IconButton({ label, disabled, onClick, children }: { label: string; disabled?: boolean; onClick: () => void; children: ReactNode }) {
  return (
    <button
      type="button"
      className="size-28 grid place-items-center p-0 cursor-pointer [border:1px_solid_#000] rounded-[6px] text-ink [background:linear-gradient(#3a3d44,#26282d)] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.1),0_2px_3px_rgba(0,0,0,0.45)] hover:not-disabled:[background:linear-gradient(#43464e,#2b2e33)] active:not-disabled:[transform:translateY(1px)] active:not-disabled:[box-shadow:inset_0_1px_2px_rgba(0,0,0,0.5)] disabled:opacity-32 disabled:cursor-default"
      aria-label={label}
      title={label}
      disabled={disabled}
      onClick={onClick}
    >
      <svg
        viewBox="0 0 16 16"
        width="16"
        height="16"
        aria-hidden="true"
        fill="none"
        stroke="currentColor"
        strokeWidth="1.7"
        strokeLinecap="round"
        strokeLinejoin="round"
      >
        {children}
      </svg>
    </button>
  );
}

function Toggle({
  on,
  disabled,
  tone = 'green',
  title,
  onClick,
  children,
}: {
  on: boolean;
  disabled?: boolean;
  tone?: 'green' | 'red';
  title: string;
  onClick: () => void;
  children: ReactNode;
}) {
  return (
    <button
      type="button"
      className={`flex items-center gap-6 h-28 py-0 pr-8 pl-7 cursor-pointer [border:1px_solid_#000] rounded-[6px] font-display text-[12px] font-bold tracking-[0.1em] uppercase text-muted [background:linear-gradient(#3a3d44,#26282d)] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.1),0_2px_3px_rgba(0,0,0,0.45)] [&.is-on]:text-ink disabled:opacity-38 disabled:cursor-default is-${tone} ${on ? 'is-on' : ''}`}
      aria-pressed={on}
      title={title}
      disabled={disabled}
      onClick={onClick}
    >
      <Led on={on} color={tone} size={8} />
      {children}
    </button>
  );
}

// ------------------------------------------------------------- track strip

function TrackStrip({ project, status }: { project: RecProject; status: RecorderStatus | undefined }) {
  const k = project.selected;
  const t = project.tracks[k];
  if (!t) return null;
  const set = (change: Record<string, unknown>) => void rec.track(k, change).then(report);
  const frozen = status?.frozen[k] ?? 1;
  return (
    <aside
      className="flex-none w-176 flex flex-col gap-7 px-10 pt-8 pb-10 [border-left:1px_solid_#000] overflow-y-auto bg-[#222429] [background-image:linear-gradient(90deg,rgba(0,0,0,0.25),rgba(255,255,255,0.03)_12%,rgba(0,0,0,0.1))] [box-shadow:inset_1px_0_0_rgba(255,255,255,0.07),-4px_0_10px_rgba(0,0,0,0.45)]"
      style={{ '--clip': TRACK_COLORS[k % TRACK_COLORS.length] } as CSSProperties}
      aria-label={`${t.name} channel`}
    >
      <header className="flex items-center gap-8 pb-7 [border-bottom:1px_solid_rgba(0,0,0,0.6)] [box-shadow:0_1px_0_rgba(255,255,255,0.05)]">
        <span className="size-22 flex-none grid place-items-center rounded-[5px] font-display font-extrabold text-[14px] text-[#111] [background:var(--clip)] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.4),0_0_8px_color-mix(in_srgb,var(--clip)_45%,transparent)]">
          {k + 1}
        </span>
        <span className="truncate flex-1 min-w-0 font-display text-[15px] font-bold tracking-[0.08em] uppercase">{t.name}</span>
      </header>
      <button
        type="button"
        className={`flex items-center gap-7 h-28 py-0 px-8 cursor-pointer [border:1px_solid_#000] rounded-[6px] text-muted [background:linear-gradient(#141518,#0e0f11)] [box-shadow:inset_0_1px_3px_rgba(0,0,0,0.8),0_1px_0_rgba(255,255,255,0.06)] text-left [&.is-on]:text-ink ${t.rigBypass ? '' : 'is-on'}`}
        aria-pressed={!t.rigBypass}
        title={t.rigBypass ? 'The rig is off: the track plays as recorded' : 'The track plays through its rig'}
        onClick={() => set({ rigBypass: !t.rigBypass })}
      >
        <Led on={!t.rigBypass} color="amber" size={8} />
        <span className="truncate flex-1 min-w-0 text-[11px] font-semibold">{t.rigBypass ? 'Rig off' : t.rigName}</span>
        {!t.rigBypass && frozen < 1 && <span className="text-[10px] font-bold text-[#ffc44d] tabular-nums">{Math.round(frozen * 100)}%</span>}
      </button>
      <div className="recStripEq flex justify-between py-3 px-2 rounded-[8px] bg-[rgba(0,0,0,0.22)] [box-shadow:inset_0_1px_3px_rgba(0,0,0,0.7),0_1px_0_rgba(255,255,255,0.05)]">
        {(['Low', 'Mid', 'High'] as const).map((band, b) => (
          <Knob
            key={band}
            param={param(`rec.eq${b}`, band, -15, 15, t.eq[b] ?? 0, 'dB')}
            onChange={(v) => set({ eq: t.eq.map((x, i) => (i === b ? Math.round(v * 10) / 10 : x)) })}
            look="chrome"
            size={30}
          />
        ))}
      </div>
      <div className="recStripMix flex items-center justify-between gap-8 flex-1 min-h-126">
        <div className="flex flex-col items-center gap-8">
          <Knob param={param('rec.pan', 'Pan', -1, 1, t.pan, '')} onChange={(v) => set({ pan: Math.abs(v) < 0.02 ? 0 : v })} look="chrome" size={28} />
        </div>
        <Fader
          param={param('rec.volume', 'Volume', -60, 6, t.volumeDb, 'dB', 0, -12)}
          onChange={(v) => set({ volumeDb: v })}
          label={`${t.name} volume`}
          height={124}
          marks={[6, 0, -12, -24, -48]}
        />
        <StripMeter peak={status?.peaks[k] ?? 0} />
      </div>
    </aside>
  );
}

function StripMeter({ peak }: { peak: number }) {
  const db = peak > 0 ? 20 * Math.log10(peak) : -100;
  const pct = Math.max(0, Math.min(100, ((db + 60) / 66) * 100));
  return (
    <div className={`${loopMeterClass} [&&]:h-124`} aria-hidden="true">
      <span className={db > -0.1 ? 'is-clip' : ''} style={{ height: `${pct}%` }} />
    </div>
  );
}
