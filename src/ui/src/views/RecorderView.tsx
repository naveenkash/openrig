// The 8-track recorder (F22; the reference app manual §4.1.1), shown in place of
// the chain in Recorder mode, under the selected track's rig.
//
// Top: the project menu, undo, the transport, loop and punch, the counter
// and the metronome. Left: each track's head (arm, mute, solo, rig on/off,
// input). Middle: the timeline, with the loop (green) and punch (red)
// regions on the ruler, and the clips. Right: the selected track's EQ, pan
// and volume, and the practice speed and pitch.
//
// Clips: drag to move (to another track too), drag the bottom corners to
// crop, the top corners for fades, the line for gain. Right-click for more.
// Keys: Space play/stop, R record, Return rewind, S split, L loop,
// ⌘Z/⇧⌘Z, ⌘C/⌘X/⌘V/⌘D, Delete.
import { fieldClass, loopMeterClass, metronomeBeatClass, metronomeBeatsClass, metronomeSwitchClass, recGroupClass, recorderClass } from '../ui/classes';
import { useEffect, useRef, useState, type CSSProperties, type KeyboardEvent as ReactKeyboardEvent, type ReactNode } from 'react';
import { backend } from '../bridge/backend';
import type { ParamInfo, RecProject, RecorderStatus } from '../bridge/types';
import { ContextMenu, type MenuItem } from '../components/ContextMenu';
import { Led } from '../components/Controls';
import { Fader } from '../components/Fader';
import { Knob } from '../components/Knob';
import { Confirm } from '../components/Modal';
import { useMeters } from '../state/meters';
import { clipAt, enableRecorder, formatPosition, onRecorderError, rec, recorderStore, report, update, useRecorder } from '../state/recorder';
import { Timeline } from './RecTimeline';
import { TRACK_COLORS } from './recView';
import { Dropdown } from '../components/Dropdown';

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
  const { project } = useRecorder();
  const status = useMeters().recorder;
  const [startError, setStartError] = useState('');
  const [toast, setToast] = useState('');
  const toastTimer = useRef(0);
  onRecorderError((message) => {
    setToast(message);
    window.clearTimeout(toastTimer.current);
    toastTimer.current = window.setTimeout(() => setToast(''), 5000);
  });
  useEffect(() => {
    void enableRecorder().then(setStartError);
    return () => void backend.invoke('recorderView', { open: false });
  }, []);
  if (!project) return <section className={`recorder ${recorderClass} is-loading`}>{startError || 'Starting the recorder…'}</section>;

  return (
    <section className={`recorder ${recorderClass}`} tabIndex={-1} aria-label="Recorder" onKeyDown={(e) => onKeys(e, project, status)}>
      <Transport project={project} status={status} />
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
      {toast && (
        <div
          className="absolute left-[50%] bottom-14 [transform:translateX(-50%)] z-20 max-w-[70%] py-8 px-14 rounded-[8px] text-[12px] text-ink cursor-pointer [background:linear-gradient(#3a2222,#2a1717)] [border:1px_solid_#000] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.08),0_8px_22px_rgba(0,0,0,0.6)] [animation:rec-toast_0.18s_var(--ease-out)] motion-reduce:[animation:none]"
          role="status"
          onClick={() => setToast('')}
        >
          {toast}
        </div>
      )}
    </section>
  );
}

function isTyping(t: EventTarget | null) {
  return t instanceof HTMLElement && (t.tagName === 'INPUT' || t.tagName === 'TEXTAREA' || t.tagName === 'SELECT' || t.isContentEditable);
}

function onKeys(e: ReactKeyboardEvent, project: RecProject, status: RecorderStatus | undefined) {
  if (isTyping(e.target)) return;
  const { selection } = recorderStore();
  const position = status?.position ?? 0;
  const key = e.key.toLowerCase();
  const mod = e.metaKey || e.ctrlKey;
  const done = () => {
    e.preventDefault();
    e.stopPropagation();
  };
  if (mod) {
    if (key === 'z') void (e.shiftKey ? rec.redo() : rec.undo()).then(report);
    else if (key === 'c') void rec.edit('copy', { clips: selection }).then(report);
    else if (key === 'x') void rec.edit('cut', { clips: selection }).then(report);
    else if (key === 'v') void rec.edit('paste', { track: project.selected, at: position }).then(report);
    else if (key === 'd') selection.forEach((clip) => void rec.edit('duplicate', { clip }).then(report));
    else if (key === 's') void backend.invoke('recorderSave', { as: e.shiftKey }).then(report);
    else return;
    return done();
  }
  if (key === ' ') void rec.transport('playStop').then(report);
  else if (key === 'r') void rec.transport('record').then(report);
  else if (key === 'enter' || key === 'home') void rec.transport('rewind').then(report);
  else if (key === 'l') void rec.set({ loop: { ...project.loop, on: !project.loop.on } }).then(report);
  else if (key === 'delete' || key === 'backspace') void rec.edit('delete', { clips: selection }).then(report);
  else if (key === 's') {
    // Split the selected clips at the playhead, or the clip under it.
    const clips = selection.length ? selection : [clipAt(project, project.selected, position)?.id].filter((x): x is number => x !== undefined);
    clips.forEach((clip) => void rec.edit('split', { clip, at: position }));
  } else return;
  done();
}

// ------------------------------------------------------------- transport

function Transport({ project, status }: { project: RecProject; status: RecorderStatus | undefined }) {
  const { timeDisplay } = useRecorder();
  const playing = status?.transport === 'playing';
  const counting = status?.transport === 'countIn';
  const recording = status?.recording ?? false;
  return (
    <div className="flex-none flex items-center gap-9 h-54 py-0 px-10 [border-bottom:1px_solid_#000] overflow-hidden bg-[#24262b] [background-image:linear-gradient(180deg,rgba(255,255,255,0.07),rgba(255,255,255,0)_30%,rgba(0,0,0,0.28))] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.12),0_2px_6px_rgba(0,0,0,0.5)] relative z-4">
      <ProjectMenu project={project} position={status?.position ?? 0} />
      <div className={recGroupClass}>
        <IconButton label={project.canUndo ? `Undo ${project.undoLabel}` : 'Undo'} disabled={!project.canUndo} onClick={() => void rec.undo().then(report)}>
          <path d="M6 3 2.5 6.5 6 10M3 6.5h6.5a3.5 3.5 0 0 1 0 7H7" />
        </IconButton>
        <IconButton label={project.canRedo ? `Redo ${project.redoLabel}` : 'Redo'} disabled={!project.canRedo} onClick={() => void rec.redo().then(report)}>
          <path d="M10 3l3.5 3.5L10 10M13 6.5H6.5a3.5 3.5 0 0 0 0 7H9" />
        </IconButton>
      </div>
      <div
        className="flex-none flex gap-3 p-3 rounded-[9px] bg-[#08090a] [box-shadow:inset_0_1px_3px_rgba(0,0,0,0.9),0_1px_0_rgba(255,255,255,0.08)]"
        role="group"
        aria-label="Transport"
      >
        <DeckButton label="Rewind" onClick={() => void rec.transport('rewind').then(report)}>
          <path d="M3 3v10M13 3 6 8l7 5z" fill="currentColor" />
        </DeckButton>
        <DeckButton label="Stop" onClick={() => void rec.transport('stop').then(report)}>
          <rect x="3.5" y="3.5" width="9" height="9" rx="1" fill="currentColor" />
        </DeckButton>
        <DeckButton label="Play" on={playing && !recording} kind="play" onClick={() => void rec.transport(playing ? 'stop' : 'play').then(report)}>
          <path d="M4.5 2.5v11l9-5.5z" fill="currentColor" />
        </DeckButton>
        <DeckButton
          label={status?.practice ? 'Record (off while the speed or pitch is changed)' : 'Record'}
          on={recording || counting}
          kind="rec"
          disabled={status?.practice}
          onClick={() => void rec.transport('record').then(report)}
        >
          <circle cx="8" cy="8" r="5" fill="currentColor" />
        </DeckButton>
      </div>
      <div className={recGroupClass}>
        <Toggle
          on={project.loop.on}
          disabled={project.loop.end <= project.loop.start}
          title="Loop (drag on the ruler's top strip to set it)"
          onClick={() => void rec.set({ loop: { ...project.loop, on: !project.loop.on } })}
        >
          Loop
        </Toggle>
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
      <button
        type="button"
        className={`group/recCounter flex-none flex flex-col items-end justify-center gap-0 w-132 h-40 py-0 px-12 cursor-pointer [border:1px_solid_#000] rounded-[7px] [background:linear-gradient(#0b0a06,#14110a)] [box-shadow:inset_0_2px_5px_rgba(0,0,0,0.9),inset_0_0_18px_rgba(255,180,60,0.05),0_1px_0_rgba(255,255,255,0.08)] ${recording ? 'is-recording' : ''}`}
        title="Click to switch between bars and time"
        onClick={() => update({ timeDisplay: timeDisplay === 'bars' ? 'time' : 'bars' })}
      >
        <span className="font-display text-[22px] font-semibold leading-none tracking-[0.04em] tabular-nums text-[#ffc44d] [text-shadow:0_0_10px_rgba(255,196,77,0.45)] group-[.is-recording]/recCounter:text-[#ff6b5a] group-[.is-recording]/recCounter:[text-shadow:0_0_10px_rgba(255,90,72,0.5)]">
          {counting ? `Count ${status?.countIn ?? ''}` : formatPosition(project, status?.position ?? 0, timeDisplay)}
        </span>
        <span className="text-[9px] font-semibold tracking-[0.14em] uppercase text-[rgba(255,196,77,0.45)]">
          {counting ? 'in' : timeDisplay === 'bars' ? 'bar.beat' : 'min:sec'}
        </span>
      </button>
      <div
        className={`${recGroupClass} recMetro py-5 px-9 rounded-[8px] bg-[rgba(0,0,0,0.25)] [box-shadow:inset_0_1px_3px_rgba(0,0,0,0.7),0_1px_0_rgba(255,255,255,0.06)]`}
      >
        <button
          type="button"
          className={metronomeSwitchClass}
          aria-pressed={project.settings.metronome}
          title="Metronome click on or off"
          onClick={() => void rec.set({ metronome: !project.settings.metronome })}
        >
          <Led on={project.settings.metronome} color="green" size={9} />
          Click
        </button>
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
        <Dropdown
          className={fieldClass}
          aria-label="Time signature"
          value={project.beatsPerBar}
          onChange={(e) => void rec.set({ beatsPerBar: Number(e.target.value) })}
        >
          {[2, 3, 4, 5, 6, 7].map((n) => (
            <option key={n} value={n}>
              {n}/4
            </option>
          ))}
        </Dropdown>
        <Knob
          param={param('rec.click', 'Click', 0, 100, project.settings.metronomeVolume * 100, '%', 50)}
          onChange={(v) => void rec.set({ metronomeVolume: v / 100 })}
          look="flat"
          size={24}
          hideLabel
        />
      </div>
      <div className={`${recGroupClass} recMaster ml-auto`}>
        <Knob
          param={param('rec.master', 'Master', -60, 6, project.settings.masterDb, 'dB', 0, -12)}
          onChange={(v) => void rec.set({ masterDb: v })}
          look="chrome"
          size={26}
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

function DeckButton({
  label,
  on,
  kind,
  disabled,
  onClick,
  children,
}: {
  label: string;
  on?: boolean;
  kind?: 'play' | 'rec';
  disabled?: boolean;
  onClick: () => void;
  children: ReactNode;
}) {
  return (
    <button
      type="button"
      data-kind={kind}
      className={`w-40 h-36 grid place-items-center p-0 cursor-pointer border-0 text-[#c9ccd2] [background:linear-gradient(#4a4d55,#2f3238_55%,#26282d)] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.16),inset_0_-2px_0_rgba(0,0,0,0.35),0_1px_0_#000] [transition:color_0.08s,filter_0.08s] first:[border-radius:6px_2px_2px_6px] last:[border-radius:2px_6px_6px_2px] [&&]:hover:not-disabled:[filter:brightness(1.12)] active:not-disabled:[transform:translateY(1px)] active:not-disabled:[box-shadow:inset_0_2px_3px_rgba(0,0,0,0.55)] disabled:opacity-35 disabled:cursor-default focus-visible:[outline:2px_solid_rgba(242,193,78,0.7)] focus-visible:[outline-offset:1px] focus-visible:relative focus-visible:z-1 [&.is-play.is-on]:text-[#4dff8e] [&.is-play.is-on]:[filter:drop-shadow(0_0_4px_rgba(77,255,142,0.55))] [&.is-play.is-on]:[background:linear-gradient(#2f4a39,#1f3328_55%,#1a2a21)] [&.is-rec]:text-[#c4423a] [&.is-rec.is-on]:text-[#ff5a48] [&.is-rec.is-on]:[background:linear-gradient(#5a2a26,#3c1c1a_55%,#321715)] [&.is-rec.is-on]:[animation:rec-pulse_1s_ease-in-out_infinite] motion-reduce:[&.is-rec.is-on]:[animation:none] ${kind ? `is-${kind}` : ''} ${on ? 'is-on' : ''}`}
      aria-label={label}
      aria-pressed={kind ? !!on : undefined}
      title={label}
      disabled={disabled}
      onClick={onClick}
    >
      <svg viewBox="0 0 16 16" width="15" height="15" aria-hidden="true">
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
  const speed = project.settings.speed;
  const pitch = project.settings.pitch;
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
          <div
            className="recStripPractice flex flex-col items-center gap-4 px-6 pt-5 pb-6 rounded-[8px] bg-[rgba(0,0,0,0.22)] [box-shadow:inset_0_1px_3px_rgba(0,0,0,0.7),0_1px_0_rgba(255,255,255,0.05)]"
            title="Practice: slow down or transpose the whole song. Recording is off until both are back at normal."
          >
            <button
              type="button"
              className={`p-0 border-0 [background:none] cursor-default font-display text-[10px] font-bold tracking-[0.16em] uppercase text-faint [&.is-on]:text-[#ffc44d] [&.is-on]:cursor-pointer ${speed !== 1 || pitch !== 0 ? 'is-on' : ''}`}
              disabled={speed === 1 && pitch === 0}
              title="Back to normal speed and pitch"
              onClick={() => void rec.set({ speed: 1, pitch: 0 })}
            >
              Practice{speed !== 1 || pitch !== 0 ? ' ↺' : ''}
            </button>
            <div className="flex gap-6">
              <Knob
                param={param('rec.speed', 'Speed', 0.5, 2, speed, '×', 1, 1)}
                onChange={(v) => void rec.set({ speed: Math.abs(v - 1) < 0.02 ? 1 : Math.round(v * 100) / 100 })}
                look="flat"
                size={24}
              />
              <Knob param={param('rec.pitch', 'Pitch', -12, 12, pitch, 'st')} onChange={(v) => void rec.set({ pitch: Math.round(v) })} look="flat" size={24} />
            </div>
          </div>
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
