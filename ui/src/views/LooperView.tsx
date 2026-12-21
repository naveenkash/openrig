// The looper (F21; the reference app manual §4.1.2), shown in place of the chain
// in Looper mode: two tracks, each a big button with an LED ring, its mode,
// stop, undo and redo, and a volume fader; between them, play/stop for both,
// the stop mode, the master level and the metronome.
//
// The ring: flashing amber while counting in, filling red while recording,
// red and green while overdubbing, green while playing. Right-click a
// track's button to clear or export it, or everything.
import { useEffect, useState, type ReactNode } from 'react';
import { backend } from '../bridge/backend';
import type { LoopMode, LooperStatus, LoopTrack, ParamInfo } from '../bridge/types';
import { ContextMenu, type MenuItem } from '../components/ContextMenu';
import { Led } from '../components/Controls';
import { Fader } from '../components/Fader';
import { Knob } from '../components/Knob';
import { Confirm } from '../components/Modal';
import { useMeters } from '../state/meters';
import { TempoControl } from './BottomBar';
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
  const looper = useMeters().looper;
  const [error, setError] = useState('');
  useEffect(() => {
    void backend.invoke('looperEnable').then((r) => !r.ok && setError(r.error ?? 'The looper could not start'));
  }, []);
  if (!looper) return <section className="looper looper--loading">{error || 'Starting the looper…'}</section>;
  const running = looper.tracks.some((t) => t.state === 'playing' || t.state === 'overdubbing' || t.state === 'recording') || looper.countIn > 0;
  const hasLoops = looper.tracks.some((t) => t.length > 0 && t.state !== 'recording' && t.state !== 'empty');

  return (
    <section className="looper" aria-label="Looper">
      <TrackPanel k={0} looper={looper} />
      <div className="looper__centre">
        <div className="looper__transport">
          <button
            type="button"
            className={`looper__play${running ? ' is-running' : ''}`}
            aria-label={running ? 'Stop all' : 'Play all'}
            title={running ? 'Stop both tracks' : 'Play both tracks from the top'}
            disabled={!hasLoops && !running}
            onClick={() => send('playStop')}
          >
            {running ? <StopGlyph /> : <PlayGlyph />}
          </button>
          <div className="looper__transport-side">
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
    <div className={`loop-track loop-track--${k === 0 ? 'left' : 'right'}`}>
      <div className="loop-track__head">
        <span className="loop-track__name">Track {k + 1}</span>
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
      <div className="loop-track__body">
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
        <div className="loop-track__keys">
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
        <div className="loop-track__fader">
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
      className={`loop-button is-${s}`}
      aria-label={`Track ${k + 1}: ${s}. Press to ${next.toLowerCase()}`}
      title={`${next} (right-click for more)`}
      onClick={onPress}
      onContextMenu={onMenu}
    >
      <svg className="loop-button__ring" viewBox="-60 -60 120 120" aria-hidden="true">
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
              className={`loop-led${on ? ` is-lit is-${colour}` : ''}`}
            />
          );
        })}
      </svg>
      <span className="loop-button__cap">
        <span className="loop-button__glyph" aria-hidden="true">
          {s === 'countIn' ? (
            countIn
          ) : s === 'empty' || s === 'recording' ? (
            <span className="loop-button__dot" />
          ) : s === 'overdubbing' ? (
            <span className="loop-button__dot loop-button__dot--dub" />
          ) : s === 'stopped' ? (
            <StopGlyph />
          ) : (
            <PlayGlyph />
          )}
        </span>
        <span className="loop-button__state">{STATE_LABEL[s]}</span>
        <span className="loop-button__time">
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
    <div className="looper__cycle" title="The first loop's length: the other track's loop is a whole number of these">
      <div className="looper__cycle-text">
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
      <div className="looper__cycle-bar">
        <span style={{ width: `${progress * 100}%` }} />
      </div>
    </div>
  );
}

function Metronome({ looper }: { looper: LooperStatus }) {
  const locked = looper.loopBpm > 0;
  return (
    <div className={`metronome${looper.metronome ? ' is-on' : ''}`} role="group" aria-label="Metronome">
      <div className="metronome__row">
        <button
          type="button"
          className="metronome__switch"
          aria-pressed={looper.metronome}
          title="Metronome click on or off"
          onClick={() => setLooper({ metronome: !looper.metronome })}
        >
          <Led on={looper.metronome} color="green" size={9} />
          Click
        </button>
        <div className="metronome__beats" aria-hidden="true">
          {Array.from({ length: looper.beatsPerBar }, (_, i) => (
            <span key={`${i}-${looper.beatCount}`} className={`metronome__beat${i === 0 ? ' is-down' : ''}${looper.beat === i ? ' is-lit' : ''}`} />
          ))}
        </div>
        {locked ? (
          <span className="metronome__locked" title="The loop was recorded to the click, so the click follows the loop">
            {looper.loopBpm.toFixed(1)} BPM · locked
          </span>
        ) : (
          <TempoControl />
        )}
      </div>
      <div className="metronome__row metronome__row--settings">
        <label className="metronome__field">
          Count-in
          <Dropdown className="field" value={looper.countInBars} onChange={(e) => setLooper({ countInBars: Number(e.target.value) })}>
            <option value={0}>Off</option>
            <option value={1}>1 bar</option>
            <option value={2}>2 bars</option>
          </Dropdown>
        </label>
        <label className="metronome__field">
          Beats
          <Dropdown className="field" value={looper.beatsPerBar} onChange={(e) => setLooper({ beatsPerBar: Number(e.target.value) })}>
            {[2, 3, 4, 5, 6, 7].map((n) => (
              <option key={n} value={n}>
                {n}/4
              </option>
            ))}
          </Dropdown>
        </label>
        <button
          type="button"
          className={`btn btn--small${looper.metronomeMute ? ' btn--on' : ''}`}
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
    <div className="seg seg--inline loop-seg" role="radiogroup" aria-label={label}>
      {options.map(([v, text]) => (
        <button key={v} type="button" role="radio" aria-checked={value === v} className={`seg__btn${value === v ? ' is-on' : ''}`} onClick={() => onChange(v)}>
          {text}
        </button>
      ))}
    </div>
  );
}

function KeyButton({ label, disabled, on, onClick, children }: { label: string; disabled?: boolean; on?: boolean; onClick: () => void; children: ReactNode }) {
  return (
    <button type="button" className={`loop-key${on ? ' is-on' : ''}`} aria-label={label} title={label} disabled={disabled} onClick={onClick}>
      {children}
      <span className="loop-key__label">{label}</span>
    </button>
  );
}

function LevelBar({ peak }: { peak: number }) {
  const db = peak > 0 ? 20 * Math.log10(peak) : -100;
  const pct = Math.max(0, Math.min(100, ((db + 60) / 66) * 100));
  return (
    <div className="loop-meter" aria-hidden="true">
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
