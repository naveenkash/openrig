// The looper (F21; the reference app manual §4.1.2), shown in place of the chain
// in Looper mode: two tracks, each a big button with an LED ring, its mode,
// stop, undo and redo, and a volume fader; between them, play/stop for both,
// the stop mode, the master level and the metronome.
//
// The ring: flashing amber while counting in, filling red while recording,
// red and green while overdubbing, green while playing. Right-click a
// track's button to clear or export it, or everything.
import {
  btnClass,
  fieldClass,
  loopButtonDotClass,
  loopMeterClass,
  looperClass,
  metronomeBeatClass,
  metronomeBeatsClass,
  metronomeFieldClass,
  metronomeRowClass,
  metronomeSwitchClass,
  segBtnClass,
  segClass,
} from '../ui/classes';
import { useEffect, useState, type ReactNode } from 'react';
import { backend } from '../bridge/backend';
import type { LoopMode, LooperStatus, LoopTrack, ParamInfo } from '../bridge/types';
import { ContextMenu, type MenuItem } from '../components/ContextMenu';
import { Led } from '../components/Controls';
import { Fader } from '../components/Fader';
import { Knob } from '../components/Knob';
import { Confirm } from '../components/Modal';
import { useMeter } from '../state/meters';
import { TempoControl } from './TempoControl';
import { Dropdown } from '../components/Dropdown';

const send = (op: string, track = 0) => void backend.invoke('looper', { op, track });
const setLooper = (change: Record<string, unknown>) => void backend.invoke('setLooper', change);

const toDb = (gain: number) => (gain <= 0.001 ? -60 : Math.max(-60, Math.min(6, 20 * Math.log10(gain))));
const fromDb = (db: number) => (db <= -59.9 ? 0 : 10 ** (db / 20));
const dbParam = (id: string, name: string, value: number): ParamInfo => ({
  id,
  name,
  min: -60,
  max: 6,
  default: 0,
  value,
  unit: 'dB',
  kind: 'continuous',
  skew: -12,
});

export function LooperView() {
  const looper = useMeter((m) => m.looper);
  const [error, setError] = useState('');
  useEffect(() => {
    void backend.invoke('looperEnable').then((r) => !r.ok && setError(r.error ?? 'The looper could not start'));
  }, []);
  if (!looper) return <section className={`looper ${looperClass} is-loading`}>{error || 'Starting the looper…'}</section>;
  const running = looper.tracks.some((t) => t.state === 'playing' || t.state === 'overdubbing' || t.state === 'recording') || looper.countIn > 0;
  const hasLoops = looper.tracks.some((t) => t.length > 0 && t.state !== 'recording' && t.state !== 'empty');

  return (
    <section className={`looper ${looperClass}`} aria-label="Looper">
      <TrackPanel k={0} looper={looper} />
      <div className="flex flex-col gap-10 min-w-0">
        <div className="flex items-center gap-12 py-10 px-12 rounded-[10px] [background:linear-gradient(rgba(0,0,0,0.22),rgba(0,0,0,0.32))] [box-shadow:inset_0_1px_3px_rgba(0,0,0,0.7),0_1px_0_rgba(255,255,255,0.06)]">
          <button
            type="button"
            className={`size-58 flex-none rounded-[50%] border-0 cursor-pointer grid place-items-center text-[#12291b] [background:radial-gradient(circle_at_40%_32%,#b9ffd2,#3fd27a_45%,#16733c)] [box-shadow:0_0_0_2px_#0b0c0d,0_0_0_3px_rgba(255,255,255,0.07),inset_0_2px_2px_rgba(255,255,255,0.5),0_4px_10px_rgba(0,0,0,0.55)] [&_svg]:size-22 [&.is-running]:text-[#2b0c08] [&.is-running]:[background:radial-gradient(circle_at_40%_32%,#ffc9bf,#ff5a40_45%,#9c1f0f)] disabled:opacity-40 disabled:cursor-default disabled:[filter:saturate(0.3)] ${running ? 'is-running' : ''}`}
            aria-label={running ? 'Stop all' : 'Play all'}
            title={running ? 'Stop both tracks' : 'Play both tracks from the top'}
            disabled={!hasLoops && !running}
            onClick={() => send('playStop')}
          >
            {running ? <StopGlyph /> : <PlayGlyph />}
          </button>
          <div className="flex-1 flex flex-col gap-8 min-w-0">
            <Segmented
              label="Stop"
              value={looper.stopMode}
              options={[
                ['atEnd', 'At end'],
                ['sudden', 'Now'],
              ]}
              onChange={(v) => setLooper({ stopMode: v })}
            />
            <CycleReadout looper={looper} />
          </div>
          <Knob param={dbParam('looper.master', 'Master', toDb(looper.master))} onChange={(v) => setLooper({ master: fromDb(v) })} look="chrome" size={40} />
        </div>
        <Metronome looper={looper} />
      </div>
      <TrackPanel k={1} looper={looper} />
    </section>
  );
}

function TrackPanel({ k, looper }: { k: 0 | 1; looper: LooperStatus }) {
  const t = looper.tracks[k];
  const [menu, setMenu] = useState<{ x: number; y: number } | null>(null);
  const [confirm, setConfirm] = useState<null | 'clear' | 'clearAll' | number>(null);
  const anyLoop = looper.tracks.some((x) => x.state !== 'empty');
  const modes = looper.tracks.map((x) => x.mode);
  const items: MenuItem[] = [
    { label: `Clear Track ${k + 1}`, action: () => setConfirm('clear'), danger: true, disabled: t.state === 'empty' },
    { label: `Export Track ${k + 1}…`, action: () => void backend.invoke('exportLoop', { which: String(k + 1) }), disabled: !hasLoop(t) },
    { label: 'Clear All', action: () => setConfirm('clearAll'), danger: true },
    { label: 'Export Mix…', action: () => void backend.invoke('exportLoop', { which: 'mix' }) },
    // The longest loop: changing it clears both tracks.
    ...[60, 180, 300, 600].map((s) => ({
      label: `${looper.maxSeconds === s ? '✓ ' : ''}Longest loop: ${s / 60} min`,
      action: () => (anyLoop ? setConfirm(s) : setLooper({ maxSeconds: s })),
      disabled: looper.maxSeconds === s,
    })),
  ];
  return (
    <div
      className={`group/loopTrack flex flex-col gap-10 min-w-0 px-14 pt-10 pb-12 rounded-[10px] [background:linear-gradient(rgba(0,0,0,0.22),rgba(0,0,0,0.32))] [box-shadow:inset_0_1px_3px_rgba(0,0,0,0.7),0_1px_0_rgba(255,255,255,0.06)] is-${k === 0 ? 'left' : 'right'}`}
    >
      <div className="flex items-center justify-between gap-10">
        <span className="font-display text-[14px] font-bold tracking-[0.18em] uppercase whitespace-nowrap text-[#e7e3d9] [text-shadow:0_-1px_0_rgba(0,0,0,0.6)]">
          Track {k + 1}
        </span>
        <Segmented
          label="Mode"
          value={t.mode}
          options={[
            ['recOdPlay', 'Rec › Dub › Play'],
            ['recPlayOd', 'Rec › Play › Dub'],
          ]}
          onChange={(v) => setLooper({ modes: modes.map((m, i) => (i === k ? v : m)) as LoopMode[] })}
        />
      </div>
      <div className="flex items-center gap-16 flex-1 group-[.is-right]/loopTrack:[flex-direction:row-reverse]">
        <LoopButton
          track={t}
          k={k}
          countIn={looper.countIn}
          onPress={() => send('press', k)}
          onMenu={(e) => {
            e.preventDefault();
            setMenu({ x: e.clientX, y: e.clientY });
          }}
        />
        <div className="flex flex-col gap-6">
          <KeyButton label="Stop" disabled={t.state === 'empty' || t.state === 'stopped'} on={t.stopPending} onClick={() => send('stop', k)}>
            <StopGlyph />
          </KeyButton>
          <KeyButton label="Undo" disabled={!t.canUndo} onClick={() => send('undo', k)}>
            <UndoGlyph />
          </KeyButton>
          <KeyButton label="Redo" disabled={!t.canRedo} onClick={() => send('redo', k)}>
            <UndoGlyph flip />
          </KeyButton>
        </div>
        <div className="loopTrackFader flex items-center gap-6 ml-auto group-[.is-right]/loopTrack:ml-0 group-[.is-right]/loopTrack:mr-auto">
          <Fader
            param={dbParam(`looper.volume${k + 1}`, `Track ${k + 1}`, toDb(t.volume))}
            onChange={(v) => setLooper({ volume: looper.tracks.map((x, i) => (i === k ? fromDb(v) : x.volume)) })}
            label={`Track ${k + 1} volume`}
            height={128}
            marks={[6, 0, -12, -24, -48]}
          />
          <LevelBar peak={t.peak} />
        </div>
      </div>
      {menu && <ContextMenu x={menu.x} y={menu.y} items={items} onClose={() => setMenu(null)} />}
      {typeof confirm === 'number' && (
        <Confirm
          title={`Longest loop: ${confirm / 60} min?`}
          message="Changing the longest loop makes room again, which erases both loops."
          confirmLabel="Change and erase"
          danger
          onConfirm={() => setLooper({ maxSeconds: confirm })}
          onClose={() => setConfirm(null)}
        />
      )}
      {(confirm === 'clear' || confirm === 'clearAll') && (
        <Confirm
          title={confirm === 'clear' ? `Clear Track ${k + 1}?` : 'Clear both tracks?'}
          message={confirm === 'clear' ? 'The loop on this track is erased. Undo can’t bring it back.' : 'Both loops are erased. Undo can’t bring them back.'}
          confirmLabel="Clear"
          danger
          onConfirm={() => send(confirm, k)}
          onClose={() => setConfirm(null)}
        />
      )}
    </div>
  );
}

const hasLoop = (t: LoopTrack) => t.length > 0 && (t.state === 'playing' || t.state === 'stopped' || t.state === 'overdubbing');

const STATE_LABEL: Record<LoopTrack['state'], string> = {
  empty: 'Rec',
  countIn: 'Count',
  recording: 'Rec',
  playing: 'Play',
  overdubbing: 'Dub',
  stopped: 'Stopped',
};

// The big button. The ring is 40 LEDs; the lit ones show the position in
// the loop (or, while recording the first loop, the seconds going by).
function LoopButton({
  track,
  k,
  countIn,
  onPress,
  onMenu,
}: {
  track: LoopTrack;
  k: number;
  countIn: number;
  onPress: () => void;
  onMenu: (e: React.MouseEvent) => void;
}) {
  const N = 40;
  const s = track.state;
  const fraction = s === 'recording' ? (track.position % 4) / 4 : track.length > 0 ? track.position / track.length : 0;
  const lit = Math.round(fraction * N);
  const next =
    s === 'empty'
      ? 'Record'
      : s === 'countIn'
        ? 'Cancel the count-in'
        : s === 'recording'
          ? track.mode === 'recOdPlay'
            ? 'Close the loop and overdub'
            : 'Close the loop and play'
          : s === 'overdubbing'
            ? 'Play'
            : s === 'playing'
              ? 'Overdub'
              : 'Play';
  return (
    <button
      type="button"
      className={`group/loopButton size-132 relative flex-none p-0 border-0 rounded-[50%] cursor-pointer [background:radial-gradient(circle_at_50%_50%,#0c0d0f_58%,#1b1d21_59%,#0a0b0c_72%)] [box-shadow:0_0_0_1px_#000,inset_0_1px_0_rgba(255,255,255,0.08),0_6px_14px_rgba(0,0,0,0.55)] focus-visible:[outline:2px_solid_rgba(242,193,78,0.7)] focus-visible:[outline-offset:3px] is-${s}`}
      aria-label={`Track ${k + 1}: ${s}. Press to ${next.toLowerCase()}`}
      title={`${next} (right-click for more)`}
      onClick={onPress}
      onContextMenu={onMenu}
    >
      <svg
        className="size-full absolute inset-0 group-[.is-countIn]/loopButton:[animation:loop-flash_0.5s_steps(2,jump-none)_infinite] motion-reduce:group-[.is-countIn]/loopButton:[animation:none]"
        viewBox="-60 -60 120 120"
        aria-hidden="true"
      >
        {Array.from({ length: N }, (_, i) => {
          const a = (i / N) * Math.PI * 2 - Math.PI / 2;
          const on = s === 'countIn' || s === 'stopped' || ((s === 'recording' || s === 'playing' || s === 'overdubbing') && i < lit);
          const colour =
            s === 'overdubbing' ? (i % 2 ? 'green' : 'red') : s === 'recording' ? 'red' : s === 'countIn' ? 'amber' : s === 'stopped' ? 'dim' : 'green';
          return (
            <rect
              key={i}
              x={-2.2}
              y={-55}
              width={4.4}
              height={9}
              rx={1.6}
              transform={`rotate(${(a * 180) / Math.PI + 90})`}
              className={`[fill:#2b2f35] [stroke:rgba(0,0,0,0.6)] [stroke-width:0.6] [transition:fill_0.05s] [&.is-lit.is-red]:[fill:#ff4b3b] [&.is-lit.is-red]:[filter:drop-shadow(0_0_3px_rgba(255,75,59,0.9))] [&&]:[&.is-lit.is-green]:[fill:#4dff8e] [&&]:[&.is-lit.is-green]:[filter:drop-shadow(0_0_3px_rgba(77,255,142,0.85))] [&&&]:[&.is-lit.is-amber]:[fill:#ffc44d] [&&&]:[&.is-lit.is-amber]:[filter:drop-shadow(0_0_3px_rgba(255,196,77,0.9))] [&&&]:[&.is-lit.is-dim]:[fill:#3a4a3f] ${on ? `is-lit is-${colour}` : ''}`}
            />
          );
        })}
      </svg>
      <span className="absolute inset-24 flex flex-col items-center justify-center gap-2 rounded-[50%] [background:radial-gradient(circle_at_38%_30%,#f5f6f7,#b5b9be_40%,#6c7076_75%,#3b3e42)] [box-shadow:inset_0_-3px_6px_rgba(0,0,0,0.35),inset_0_2px_2px_rgba(255,255,255,0.8),0_3px_6px_rgba(0,0,0,0.7),0_0_0_2px_#0b0c0d] text-[#1a1b1d] [transition:transform_0.06s,box-shadow_0.06s] group-active/loopButton:[transform:translateY(1px)_scale(0.985)] group-active/loopButton:[box-shadow:inset_0_-2px_4px_rgba(0,0,0,0.35),inset_0_2px_2px_rgba(255,255,255,0.7),0_1px_3px_rgba(0,0,0,0.7),0_0_0_2px_#0b0c0d]">
        <span className="h-18 grid place-items-center font-display text-[18px] font-extrabold text-[#2a2c30]" aria-hidden="true">
          {s === 'countIn' ? (
            countIn
          ) : s === 'empty' || s === 'recording' ? (
            <span className={loopButtonDotClass} />
          ) : s === 'overdubbing' ? (
            <span className={`${loopButtonDotClass} is-dub`} />
          ) : s === 'stopped' ? (
            <StopGlyph />
          ) : (
            <PlayGlyph />
          )}
        </span>
        <span className="font-display text-[13px] font-extrabold tracking-[0.16em] uppercase text-[#232528]">{STATE_LABEL[s]}</span>
        <span className="text-[10.5px] font-semibold tabular-nums text-[rgba(26,27,29,0.7)]">
          {track.length > 0 || s === 'recording' ? formatSeconds(s === 'recording' ? track.position : track.length) : '—'}
        </span>
      </span>
    </button>
  );
}

function CycleReadout({ looper }: { looper: LooperStatus }) {
  const master = looper.tracks.find((t) => hasLoop(t) && Math.abs(t.length - looper.cycle) < 1e-6) ?? looper.tracks.find(hasLoop);
  const progress = master && looper.cycle > 0 ? (master.position % looper.cycle) / looper.cycle : 0;
  const bars = looper.loopBpm > 0 ? (looper.cycle * looper.loopBpm) / 60 / looper.beatsPerBar : 0;
  return (
    <div className="flex flex-col gap-5" title="The first loop's length: the other track's loop is a whole number of these">
      <div className="flex items-baseline gap-8 text-[11px] text-muted tabular-nums [&_b]:font-display [&_b]:text-[16px] [&_b]:text-[#ffc44d] [&_b]:[text-shadow:0_0_8px_rgba(255,196,77,0.3)]">
        <span>Loop</span>
        <b>{looper.cycle > 0 ? formatSeconds(looper.cycle) : '—'}</b>
        {bars > 0 && (
          <span>
            {Number.isInteger(Math.round(bars * 100) / 100)
              ? `${Math.round(bars)} bar${Math.round(bars) === 1 ? '' : 's'}`
              : `${(bars * looper.beatsPerBar).toFixed(0)} beats`}
          </span>
        )}
      </div>
      <div className="h-5 rounded-[3px] bg-[#07080a] [box-shadow:inset_0_1px_2px_#000] overflow-hidden [&_span]:block [&_span]:h-full [&_span]:[background:linear-gradient(90deg,#1f8f48,#4dff8e)] [&_span]:[box-shadow:0_0_6px_rgba(77,255,142,0.5)]">
        <span style={{ width: `${progress * 100}%` }} />
      </div>
    </div>
  );
}

function Metronome({ looper }: { looper: LooperStatus }) {
  const locked = looper.loopBpm > 0;
  return (
    <div
      className={`metronome flex flex-col gap-8 py-9 px-12 rounded-[10px] [background:linear-gradient(rgba(0,0,0,0.22),rgba(0,0,0,0.32))] [box-shadow:inset_0_1px_3px_rgba(0,0,0,0.7),0_1px_0_rgba(255,255,255,0.06)] ${looper.metronome ? 'is-on' : ''}`}
      role="group"
      aria-label="Metronome"
    >
      <div className={metronomeRowClass}>
        <button
          type="button"
          className={metronomeSwitchClass}
          aria-pressed={looper.metronome}
          title="Metronome click on or off"
          onClick={() => setLooper({ metronome: !looper.metronome })}
        >
          <Led on={looper.metronome} color="green" size={9} />
          Click
        </button>
        <div className={metronomeBeatsClass} aria-hidden="true">
          {Array.from({ length: looper.beatsPerBar }, (_, i) => (
            <span key={`${i}-${looper.beatCount}`} className={`${metronomeBeatClass} ${i === 0 ? 'is-down' : ''} ${looper.beat === i ? 'is-lit' : ''}`} />
          ))}
        </div>
        {locked ? (
          <span
            className="text-[11px] font-semibold text-[#ffc44d] whitespace-nowrap"
            title="The loop was recorded to the click, so the click follows the loop"
          >
            {looper.loopBpm.toFixed(1)} BPM · locked
          </span>
        ) : (
          <TempoControl />
        )}
      </div>
      <div className={`${metronomeRowClass} is-settings`}>
        <label className={metronomeFieldClass}>
          Count-in
          <Dropdown className={fieldClass} value={looper.countInBars} onChange={(e) => setLooper({ countInBars: Number(e.target.value) })}>
            <option value={0}>Off</option>
            <option value={1}>1 bar</option>
            <option value={2}>2 bars</option>
          </Dropdown>
        </label>
        <label className={metronomeFieldClass}>
          Beats
          <Dropdown className={fieldClass} value={looper.beatsPerBar} onChange={(e) => setLooper({ beatsPerBar: Number(e.target.value) })}>
            {[2, 3, 4, 5, 6, 7].map((n) => (
              <option key={n} value={n}>
                {n}/4
              </option>
            ))}
          </Dropdown>
        </label>
        <button
          type="button"
          className={`${btnClass} is-small ${looper.metronomeMute ? 'is-on' : ''}`}
          aria-pressed={looper.metronomeMute}
          title="Silence the click but keep the lights"
          onClick={() => setLooper({ metronomeMute: !looper.metronomeMute })}
        >
          Mute
        </button>
        <Knob
          param={{
            id: 'looper.click',
            name: 'Click',
            min: 0,
            max: 100,
            default: 50,
            value: looper.metronomeVolume * 100,
            unit: '%',
            kind: 'continuous',
            skew: 0,
          }}
          onChange={(v) => setLooper({ metronomeVolume: v / 100 })}
          look="flat"
          size={26}
          hideLabel
        />
      </div>
    </div>
  );
}

function Segmented<T extends string>({ label, value, options, onChange }: { label: string; value: T; options: [T, string][]; onChange: (v: T) => void }) {
  return (
    <div className={`${segClass} is-inline loopSeg`} role="radiogroup" aria-label={label}>
      {options.map(([v, text]) => (
        <button
          key={v}
          type="button"
          role="radio"
          aria-checked={value === v}
          className={`${segBtnClass} ${value === v ? 'is-on' : ''}`}
          onClick={() => onChange(v)}
        >
          {text}
        </button>
      ))}
    </div>
  );
}

function KeyButton({ label, disabled, on, onClick, children }: { label: string; disabled?: boolean; on?: boolean; onClick: () => void; children: ReactNode }) {
  return (
    <button
      type="button"
      className={`flex items-center gap-7 h-28 py-0 pr-10 pl-8 [border:1px_solid_#000] rounded-[6px] cursor-pointer [background:linear-gradient(#3a3d44,#26282d)] text-ink [box-shadow:inset_0_1px_0_rgba(255,255,255,0.1),0_2px_3px_rgba(0,0,0,0.5)] hover:not-disabled:[background:linear-gradient(#43464e,#2b2e33)] active:not-disabled:[transform:translateY(1px)] active:not-disabled:[box-shadow:inset_0_1px_2px_rgba(0,0,0,0.5)] disabled:opacity-38 disabled:cursor-default [&.is-on]:text-[#ffc44d] ${on ? 'is-on' : ''}`}
      aria-label={label}
      title={label}
      disabled={disabled}
      onClick={onClick}
    >
      {children}
      <span className="text-[11.5px] font-semibold">{label}</span>
    </button>
  );
}

function LevelBar({ peak }: { peak: number }) {
  const db = peak > 0 ? 20 * Math.log10(peak) : -100;
  const pct = Math.max(0, Math.min(100, ((db + 60) / 66) * 100));
  return (
    <div className={loopMeterClass} aria-hidden="true">
      <span className={db > -0.1 ? 'is-clip' : db > -6 ? 'is-hot' : ''} style={{ height: `${pct}%` }} />
    </div>
  );
}

function formatSeconds(s: number) {
  if (s >= 60) return `${Math.floor(s / 60)}:${(s % 60).toFixed(1).padStart(4, '0')}`;
  return `${s.toFixed(2)} s`;
}

const PlayGlyph = () => (
  <svg viewBox="0 0 16 16" width="16" height="16" aria-hidden="true">
    <path d="M4 2.5v11l9-5.5z" fill="currentColor" />
  </svg>
);
const StopGlyph = () => (
  <svg viewBox="0 0 16 16" width="16" height="16" aria-hidden="true">
    <rect x="3.5" y="3.5" width="9" height="9" rx="1" fill="currentColor" />
  </svg>
);
const UndoGlyph = ({ flip }: { flip?: boolean }) => (
  <svg viewBox="0 0 16 16" width="16" height="16" aria-hidden="true" style={flip ? { transform: 'scaleX(-1)' } : undefined}>
    <path
      d="M6 3 2.5 6.5 6 10M3 6.5h6.5a3.5 3.5 0 0 1 0 7H7"
      fill="none"
      stroke="currentColor"
      strokeWidth="1.7"
      strokeLinecap="round"
      strokeLinejoin="round"
    />
  </svg>
);
