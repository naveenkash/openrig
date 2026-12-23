// The recorder's part of the Bottom Bar (the reference app manual §3.9), shown
// in Recorder mode: show or hide the tracks, pick a track, the transport, the
// counter, and the practice speed and pitch.
import { btnClass } from '../ui/classes';
import { useEffect, useRef, useState, type ReactNode } from 'react';
import { backend } from '../bridge/backend';
import type { RecProject, RecorderStatus } from '../bridge/types';
import { DragValue } from '../components/DragValue';
import { TracksIcon } from '../components/icons';
import { Knob } from '../components/Knob';
import { useMeters } from '../state/meters';
import { enableRecorder, formatPosition, onRecorderError, rec, report, update, useRecorder } from '../state/recorder';
import { onRecorderKeys } from './recorderKeys';

export function RecorderBar() {
  const { project, tracksOpen, timeDisplay } = useRecorder();
  const meters = useMeters();
  const status = meters.recorder;
  const [toast, setToast] = useState('');
  const toastTimer = useRef(0);
  onRecorderError((message) => {
    setToast(message);
    window.clearTimeout(toastTimer.current);
    toastTimer.current = window.setTimeout(() => setToast(''), 5000);
  });
  // The recorder has its own click: the looper's would sound on top of it.
  const looperClicks = useRef(false);
  looperClicks.current = meters.looper?.metronome ?? false;
  useEffect(() => {
    void enableRecorder();
    if (looperClicks.current) void backend.invoke('setLooper', { metronome: false });
    return () => void backend.invoke('recorderView', { open: false });
  }, []);

  return (
    <>
      {project && (
        <div className="recorder flex items-center gap-10 tight-bar:gap-6" onKeyDown={(e) => onRecorderKeys(e, project, status)}>
          <div className="flex items-center gap-6">
            <button
              type="button"
              className={`${btnClass} is-small is-icon [&&&]:py-6 [&&&]:px-8 ${tracksOpen ? 'is-on' : ''}`}
              aria-label="Tracks"
              aria-pressed={tracksOpen}
              title={tracksOpen ? 'Hide the tracks: show the selected track’s chain' : 'Show the tracks'}
              onClick={() => update({ tracksOpen: !tracksOpen })}
            >
              <TracksIcon />
            </button>
            <TrackButtons project={project} />
          </div>
          <Transport project={project} status={status} />
          <Counter project={project} status={status} timeDisplay={timeDisplay} />
          <Practice project={project} />
        </div>
      )}
      {toast && (
        <div
          className="absolute left-[50%] bottom-[calc(100%+10px)] [transform:translateX(-50%)] z-20 max-w-[70%] py-8 px-14 rounded-[8px] text-[12px] text-ink cursor-pointer [background:linear-gradient(#3a2222,#2a1717)] [border:1px_solid_#000] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.08),0_8px_22px_rgba(0,0,0,0.6)] [animation:rec-toast_0.18s_var(--ease-out)] motion-reduce:[animation:none]"
          role="status"
          onClick={() => setToast('')}
        >
          {toast}
        </div>
      )}
    </>
  );
}

// The Output knob in Recorder mode: the level of all the tracks together.
export function RecorderMaster() {
  const { project } = useRecorder();
  if (!project) return null;
  return (
    <Knob
      param={{ id: 'rec.master', name: 'Output', min: -60, max: 6, default: 0, value: project.settings.masterDb, unit: 'dB', kind: 'continuous', skew: -12 }}
      onChange={(v) => void rec.set({ masterDb: v })}
      look="flat"
      size={30}
    />
  );
}

function TrackButtons({ project }: { project: RecProject }) {
  return (
    <div className="grid grid-cols-4 gap-2" role="group" aria-label="Track">
      {project.tracks.map((t, k) => (
        <button
          key={k}
          type="button"
          className={`relative w-22 tight-bar:w-20 h-17 p-0 border-0 rounded-[3px] cursor-pointer font-display text-[11px] font-bold tabular-nums text-muted bg-[#1b1c20] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.06)] hover:text-ink [&.is-on]:bg-[#08090a] [&.is-on]:text-[#ffc44d] [&.is-on]:[box-shadow:var(--recess)] ${k === project.selected ? 'is-on' : ''}`}
          aria-label={`Track ${k + 1}`}
          aria-pressed={k === project.selected}
          title={`${t.name}${t.arm ? ' (armed to record)' : ''}: select the track and its rig`}
          onClick={() => void rec.select(k).then(report)}
        >
          {k + 1}
          {t.arm && <span className="absolute right-2 top-2 size-4 rounded-[50%] bg-[#ff4b3b]" aria-hidden="true" />}
        </button>
      ))}
    </div>
  );
}

function Transport({ project, status }: { project: RecProject; status: RecorderStatus | undefined }) {
  const running = status !== undefined && status.transport !== 'stopped';
  const recording = (status?.recording ?? false) || status?.transport === 'countIn';
  const hasLoop = project.loop.end > project.loop.start;
  return (
    <div
      className="flex-none flex gap-2 p-2 rounded-[7px] bg-[#08090a] [box-shadow:inset_0_1px_3px_rgba(0,0,0,0.9),0_1px_0_rgba(255,255,255,0.08)]"
      role="group"
      aria-label="Transport"
    >
      <DeckButton
        label={status?.practice ? 'Record (off while the speed or pitch is changed)' : 'Record'}
        on={recording}
        kind="rec"
        disabled={status?.practice}
        onClick={() => void rec.transport('record').then(report)}
      >
        <circle cx="8" cy="8" r="5" fill="currentColor" />
      </DeckButton>
      <DeckButton label={running ? 'Stop' : 'Play'} on={running && !recording} kind="play" onClick={() => void rec.transport('playStop').then(report)}>
        {running ? <rect x="3.5" y="3.5" width="9" height="9" rx="1" fill="currentColor" /> : <path d="M4.5 2.5v11l9-5.5z" fill="currentColor" />}
      </DeckButton>
      <DeckButton label="Rewind" onClick={() => void rec.transport('rewind').then(report)}>
        <path d="M2.5 3v10M8.5 3.5 4 8l4.5 4.5zM13.5 3.5 9 8l4.5 4.5z" fill="currentColor" stroke="currentColor" strokeLinejoin="round" />
      </DeckButton>
      <DeckButton
        label={hasLoop ? 'Loop' : 'Loop (drag along the top of the ruler to choose what repeats)'}
        on={project.loop.on}
        kind="loop"
        disabled={!hasLoop}
        onClick={() => void rec.set({ loop: { ...project.loop, on: !project.loop.on } }).then(report)}
      >
        <path
          d="M10.5 1.8 13 4l-2.5 2.2M13 4H5.5a3 3 0 0 0-3 3v1M5.5 14.2 3 12l2.5-2.2M3 12h7.5a3 3 0 0 0 3-3V8"
          fill="none"
          stroke="currentColor"
          strokeWidth="1.6"
          strokeLinecap="round"
          strokeLinejoin="round"
        />
      </DeckButton>
    </div>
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
  kind?: 'play' | 'rec' | 'loop';
  disabled?: boolean;
  onClick: () => void;
  children: ReactNode;
}) {
  return (
    <button
      type="button"
      data-kind={kind}
      className={`w-34 tight-bar:w-26 h-30 grid place-items-center p-0 cursor-pointer border-0 text-[#c9ccd2] [background:linear-gradient(#4a4d55,#2f3238_55%,#26282d)] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.16),inset_0_-2px_0_rgba(0,0,0,0.35),0_1px_0_#000] [transition:color_0.08s,filter_0.08s] first:[border-radius:5px_2px_2px_5px] last:[border-radius:2px_5px_5px_2px] [&&]:hover:not-disabled:[filter:brightness(1.12)] active:not-disabled:[transform:translateY(1px)] active:not-disabled:[box-shadow:inset_0_2px_3px_rgba(0,0,0,0.55)] disabled:opacity-35 disabled:cursor-default focus-visible:[outline:2px_solid_rgba(242,193,78,0.7)] focus-visible:[outline-offset:1px] focus-visible:relative focus-visible:z-1 [&.is-play.is-on]:text-[#4dff8e] [&.is-play.is-on]:[background:linear-gradient(#2f4a39,#1f3328_55%,#1a2a21)] [&.is-loop.is-on]:text-[#ffc44d] [&.is-loop.is-on]:[background:linear-gradient(#4a4129,#332c1b_55%,#2a2416)] [&.is-rec]:text-[#c4423a] [&.is-rec.is-on]:text-[#ff5a48] [&.is-rec.is-on]:[background:linear-gradient(#5a2a26,#3c1c1a_55%,#321715)] [&.is-rec.is-on]:[animation:rec-pulse_1s_ease-in-out_infinite] motion-reduce:[&.is-rec.is-on]:[animation:none] ${kind ? `is-${kind}` : ''} ${on ? 'is-on' : ''}`}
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

function Counter({ project, status, timeDisplay }: { project: RecProject; status: RecorderStatus | undefined; timeDisplay: 'bars' | 'time' }) {
  const counting = status?.transport === 'countIn';
  return (
    <button
      type="button"
      className={`flex-none grid place-items-center w-104 tight-bar:w-90 h-34 p-0 cursor-pointer [border:1px_solid_#000] rounded-[6px] [background:linear-gradient(#0b0a06,#14110a)] [box-shadow:inset_0_2px_5px_rgba(0,0,0,0.9),0_1px_0_rgba(255,255,255,0.08)] font-display text-[19px] tight-bar:text-[17px] font-semibold leading-none tracking-[0.04em] tabular-nums text-[#ffc44d] [text-shadow:0_0_10px_rgba(255,196,77,0.45)] [&.is-recording]:text-[#ff6b5a] [&.is-recording]:[text-shadow:0_0_10px_rgba(255,90,72,0.5)] ${status?.recording ? 'is-recording' : ''}`}
      title={`Position in ${timeDisplay === 'bars' ? 'bars and beats' : 'minutes and seconds'}: click to switch`}
      onClick={() => update({ timeDisplay: timeDisplay === 'bars' ? 'time' : 'bars' })}
    >
      {counting ? `Count ${status?.countIn ?? ''}` : formatPosition(project, status?.position ?? 0, timeDisplay)}
    </button>
  );
}

const captionClass = 'p-0 border-0 [background:none] font-display text-[10px] font-bold tracking-[0.1em] uppercase leading-none text-faint whitespace-nowrap';

// Slow the whole song down or transpose it. Recording is off until both are
// back at normal.
function Practice({ project }: { project: RecProject }) {
  const { speed, pitch } = project.settings;
  // While dragging, the slider keeps its own value: the project comes back a
  // moment behind it.
  const [dragged, setDragged] = useState<number | null>(null);
  const shown = dragged ?? speed;
  const setSpeed = (octaves: number) => {
    const next = Math.abs(octaves) < 0.04 ? 1 : Math.round(2 ** octaves * 100) / 100;
    setDragged(next);
    void rec.set({ speed: next }).then(report);
  };
  return (
    <div className="flex items-center gap-10 tight-bar:gap-6" role="group" aria-label="Practice">
      <div className="flex flex-col items-center gap-7 w-100 tight-bar:w-64">
        <button
          type="button"
          className={`${captionClass} [&.is-on]:text-[#ffc44d] [&.is-on]:cursor-pointer ${shown !== 1 ? 'is-on' : ''}`}
          disabled={shown === 1}
          title="Back to normal speed"
          onClick={() => void rec.set({ speed: 1 }).then(report)}
        >
          Speed {shown.toFixed(2)}×{shown !== 1 ? ' ↺' : ''}
        </button>
        <input
          type="range"
          className="w-full h-12 m-0 appearance-none cursor-pointer [background:linear-gradient(#050506,#050506)_center/100%_4px_no-repeat] [&::-webkit-slider-thumb]:appearance-none [&::-webkit-slider-thumb]:size-12 [&::-webkit-slider-thumb]:rounded-[50%] [&::-webkit-slider-thumb]:bg-[#e9e6df] [&::-webkit-slider-thumb]:[box-shadow:0_1px_2px_#000]"
          aria-label="Playback speed"
          aria-valuetext={`${shown.toFixed(2)} times`}
          title="Playback speed, from half to double, at the same pitch. Double-click for normal"
          min={-1}
          max={1}
          step={0.01}
          value={Math.log2(shown)}
          onChange={(e) => setSpeed(Number(e.target.value))}
          onPointerUp={() => setDragged(null)}
          onKeyUp={() => setDragged(null)}
          onDoubleClick={() => setSpeed(0)}
        />
      </div>
      <div className="flex flex-col items-center gap-3">
        <span className={captionClass}>Pitch</span>
        <DragValue
          label="Pitch in semitones"
          value={pitch}
          min={-12}
          max={12}
          step={1}
          fineStep={1}
          perPixel={0.1}
          format={(v) => (v > 0 ? `+${v}` : String(v))}
          onChange={(v) => void rec.set({ pitch: v }).then(report)}
          title="Pitch in semitones, at the same speed: drag, scroll or double-click to type"
          className="[&&]:min-w-38 [&&]:w-38 [&&]:h-20 [&&]:px-2 [&&]:text-[13px]"
        />
      </div>
    </div>
  );
}
