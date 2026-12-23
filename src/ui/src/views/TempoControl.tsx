// The Bottom Bar's metronome, time signature, tempo and tap button.
import { btnClass, fieldClass } from '../ui/classes';
import { backend } from '../bridge/backend';
import { DragValue } from '../components/DragValue';
import { Dropdown } from '../components/Dropdown';
import { MetronomeIcon, TempoIcon } from '../components/icons';
import { useMeter } from '../state/meters';
import { useMode } from '../state/mode';
import { rec, report, useRecorder } from '../state/recorder';
import { useRig } from '../state/rig';
import { useSetting } from '../state/settings';

// Four taps or more set the tempo. In a plugin the host's tempo wins, so it's
// shown but not used.
export function TempoControl() {
  const rig = useRig();
  const fromPreset = useSetting('tempoSource', 'global')[0] === 'preset';
  return (
    <div className="flex items-center gap-6" title={rig.rig?.isStandalone ? 'Tempo' : 'Tempo (the host’s tempo is used when it sends one)'}>
      <span className="font-display text-[11px] font-bold tracking-[0.12em] text-faint tight-bar:hidden group-[.is-recorder]/bottomBar:hidden">BPM</span>
      <DragValue
        label="Tempo"
        value={rig.rig?.tempo ?? 120}
        min={40}
        max={300}
        step={1}
        fineStep={0.1}
        perPixel={0.5}
        format={(v) => v.toFixed(1)}
        onChange={(v) => void backend.invoke('setTempo', { bpm: Math.round(v * 10) / 10 })}
        title={fromPreset ? 'Tempo comes from the preset (Preferences)' : 'Tempo in BPM: drag, scroll or double-click to type'}
        className={fromPreset ? 'is-preset' : ''}
      />
      <button
        type="button"
        className={`${btnClass} is-small is-icon [&&&]:py-3 [&&&]:px-9`}
        aria-label="Tap tempo"
        title="Tap tempo: click in time with the song to set the BPM"
        onClick={() => void backend.invoke('tapTempo')}
      >
        <TempoIcon />
        <span className="group-[.is-recorder]/bottomBar:hidden">Tap</span>
      </button>
    </div>
  );
}

function MetronomeButton({ on, onClick }: { on: boolean; onClick: () => void }) {
  return (
    <button
      type="button"
      className={`${btnClass} is-small is-icon [&&&]:py-3 [&&&]:px-8 ${on ? 'is-on' : ''}`}
      aria-label="Metronome"
      aria-pressed={on}
      title={on ? 'Switch the metronome off' : 'Switch the metronome on'}
      onClick={onClick}
    >
      <MetronomeIcon />
    </button>
  );
}

function TimeSignature({ beats, onChange }: { beats: number; onChange: (beats: number) => void }) {
  return (
    <Dropdown
      className={`${fieldClass} [&&]:w-62 [&&]:py-3 [&&]:px-8`}
      aria-label="Time signature"
      title="Time signature"
      value={beats}
      onChange={(e) => onChange(Number(e.target.value))}
    >
      {[2, 3, 4, 5, 6, 7].map((n) => (
        <option key={n} value={n}>
          {n}/4
        </option>
      ))}
    </Dropdown>
  );
}

// The recorder's click belongs to its project; everywhere else the click is the
// looper's, which sounds whether or not anything is looped.
export function Metronome() {
  const mode = useMode();
  const { project } = useRecorder();
  const hasLooper = useMeter((m) => !!m.looper);
  const on = useMeter((m) => m.looper?.metronome) ?? false;
  const beats = useMeter((m) => m.looper?.beatsPerBar);
  const saved = useSetting<{ beatsPerBar?: number }>('looper', {})[0];
  if (mode === 'recorder') {
    if (!project) return null;
    return (
      <div className="flex items-center gap-6">
        <MetronomeButton on={project.settings.metronome} onClick={() => void rec.set({ metronome: !project.settings.metronome }).then(report)} />
        <TimeSignature beats={project.beatsPerBar} onChange={(beatsPerBar) => void rec.set({ beatsPerBar }).then(report)} />
      </div>
    );
  }
  // The looper only runs once it's been asked for.
  const set = async (change: Record<string, unknown>) => {
    if (!hasLooper) await backend.invoke('looperEnable');
    await backend.invoke('setLooper', change);
  };
  return (
    <div className="flex items-center gap-6">
      <MetronomeButton on={on} onClick={() => void set(on ? { metronome: false } : { metronome: true, metronomeMute: false })} />
      <TimeSignature beats={beats ?? saved.beatsPerBar ?? 4} onChange={(beatsPerBar) => void set({ beatsPerBar })} />
    </div>
  );
}
