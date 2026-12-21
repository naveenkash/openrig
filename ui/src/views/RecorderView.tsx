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
import { Timeline, TRACK_COLORS } from './RecTimeline';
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
  if (!project) return <section className="recorder recorder--loading">{startError || 'Starting the recorder…'}</section>;

  return (
    <section className="recorder" tabIndex={-1} aria-label="Recorder" onKeyDown={(e) => onKeys(e, project, status)}>
      <Transport project={project} status={status} />
      {!project.rateOk && (
        <div className="recorder__warning" role="alert">
          This project is at {(project.sampleRate / 1000).toFixed(1)} kHz but the audio device runs at {(project.deviceRate / 1000).toFixed(1)} kHz. Set the
          device to {(project.sampleRate / 1000).toFixed(1)} kHz in the audio settings to play it.
        </div>
      )}
      <div className="recorder__body">
        <Timeline project={project} status={status} />
        <TrackStrip project={project} status={status} />
      </div>
      {toast && (
        <div className="recorder__toast" role="status" onClick={() => setToast('')}>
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
    <div className="rec-transport">
      <ProjectMenu project={project} position={status?.position ?? 0} />
      <div className="rec-group">
        <IconButton label={project.canUndo ? `Undo ${project.undoLabel}` : 'Undo'} disabled={!project.canUndo} onClick={() => void rec.undo().then(report)}>
          <path d="M6 3 2.5 6.5 6 10M3 6.5h6.5a3.5 3.5 0 0 1 0 7H7" />
        </IconButton>
        <IconButton label={project.canRedo ? `Redo ${project.redoLabel}` : 'Redo'} disabled={!project.canRedo} onClick={() => void rec.redo().then(report)}>
          <path d="M10 3l3.5 3.5L10 10M13 6.5H6.5a3.5 3.5 0 0 0 0 7H9" />
        </IconButton>
      </div>
      <div className="rec-deck" role="group" aria-label="Transport">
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
      <div className="rec-group">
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
        className={`rec-counter${recording ? ' is-recording' : ''}`}
        title="Click to switch between bars and time"
        onClick={() => update({ timeDisplay: timeDisplay === 'bars' ? 'time' : 'bars' })}
      >
        <span className="rec-counter__value">{counting ? `Count ${status?.countIn ?? ''}` : formatPosition(project, status?.position ?? 0, timeDisplay)}</span>
        <span className="rec-counter__unit">{counting ? 'in' : timeDisplay === 'bars' ? 'bar.beat' : 'min:sec'}</span>
      </button>
      <div className="rec-group rec-metro">
        <button
          type="button"
          className="metronome__switch"
          aria-pressed={project.settings.metronome}
          title="Metronome click on or off"
          onClick={() => void rec.set({ metronome: !project.settings.metronome })}
        >
          <Led on={project.settings.metronome} color="green" size={9} />
          Click
        </button>
        <div className="metronome__beats" aria-hidden="true">
          {Array.from({ length: Math.min(project.beatsPerBar, 7) }, (_, i) => (
            <span
              key={`${i}-${status?.beatCount ?? 0}`}
              className={`metronome__beat${i === 0 ? ' is-down' : ''}${(playing || counting) && status?.beat === i ? ' is-lit' : ''}`}
            />
          ))}
        </div>
        <Dropdown
          className="field"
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
          className="field"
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
      <div className="rec-group rec-master">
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
        className="rec-project"
        title={project.saved ? project.folder : 'Not saved yet'}
        aria-haspopup="menu"
        onClick={(e) => {
          const r = e.currentTarget.getBoundingClientRect();
          setMenu({ x: r.left, y: r.bottom + 4 });
        }}
      >
        <span className="rec-project__label">Project</span>
        <span className="rec-project__name">
          {project.name}
          {project.modified && <span className="rec-project__dot" title="Unsaved changes" />}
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
    <button type="button" className="rec-icon" aria-label={label} title={label} disabled={disabled} onClick={onClick}>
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
      className={`deck-btn${kind ? ` deck-btn--${kind}` : ''}${on ? ' is-on' : ''}`}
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
      className={`rec-toggle rec-toggle--${tone}${on ? ' is-on' : ''}`}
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
    <aside className="rec-strip" style={{ '--clip': TRACK_COLORS[k % TRACK_COLORS.length] } as CSSProperties} aria-label={`${t.name} channel`}>
      <header className="rec-strip__head">
        <span className="rec-strip__num">{k + 1}</span>
        <span className="rec-strip__name">{t.name}</span>
      </header>
      <button
        type="button"
        className={`rec-strip__rig${t.rigBypass ? '' : ' is-on'}`}
        aria-pressed={!t.rigBypass}
        title={t.rigBypass ? 'The rig is off: the track plays as recorded' : 'The track plays through its rig'}
        onClick={() => set({ rigBypass: !t.rigBypass })}
      >
        <Led on={!t.rigBypass} color="amber" size={8} />
        <span className="rec-strip__rig-name">{t.rigBypass ? 'Rig off' : t.rigName}</span>
        {!t.rigBypass && frozen < 1 && <span className="rec-strip__freeze">{Math.round(frozen * 100)}%</span>}
      </button>
      <div className="rec-strip__eq">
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
      <div className="rec-strip__mix">
        <div className="rec-strip__col">
          <Knob param={param('rec.pan', 'Pan', -1, 1, t.pan, '')} onChange={(v) => set({ pan: Math.abs(v) < 0.02 ? 0 : v })} look="chrome" size={28} />
          <div className="rec-strip__practice" title="Practice: slow down or transpose the whole song. Recording is off until both are back at normal.">
            <button
              type="button"
              className={`rec-strip__practice-label${speed !== 1 || pitch !== 0 ? ' is-on' : ''}`}
              disabled={speed === 1 && pitch === 0}
              title="Back to normal speed and pitch"
              onClick={() => void rec.set({ speed: 1, pitch: 0 })}
            >
              Practice{speed !== 1 || pitch !== 0 ? ' ↺' : ''}
            </button>
            <div className="rec-strip__practice-knobs">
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
    <div className="loop-meter rec-strip__meter" aria-hidden="true">
      <span className={db > -0.1 ? 'is-clip' : ''} style={{ height: `${pct}%` }} />
    </div>
  );
}
