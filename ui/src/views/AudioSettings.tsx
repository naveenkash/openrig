// The standalone app's audio and MIDI settings (the reference app manual §2.2):
// devices, channels, sample rate, buffer size and MIDI inputs. Every figure
// shown is the device's own, read back after each change.
import { useEffect, useState, type ReactNode } from 'react';
import { backend } from '../bridge/backend';
import { SlidersIcon, VolumeIcon } from './icons';
import { Dropdown } from '../components/Dropdown';

export interface AudioState {
  types: string[];
  type: string;
  inputs: string[];
  outputs: string[];
  input: string;
  output: string;
  running: boolean;
  sampleRates: number[];
  bufferSizes: number[];
  sampleRate?: number;
  bufferSize?: number;
  inputChannels: string[];
  outputChannels: string[];
  inputActive: number[];
  outputActive: number[];
  inputLatency?: number;
  outputLatency?: number;
  bitDepth?: number;
  xruns?: number;
  cpu?: number;
  hasControlPanel?: boolean;
  rigLatency?: number;
  muteInput: boolean;
  error: string;
  midiInputs: { id: string; name: string; on: boolean }[];
}

const ms = (samples: number, rate: number) => `${((samples / rate) * 1000).toFixed(2)} ms`;
const khz = (rate: number) => `${(rate / 1000).toFixed(rate % 1000 ? 1 : 0)} kHz`;

// One channel, or a pair of neighbours, as a single choice.
function channelChoices(names: string[]) {
  const choices = names.map((name, i) => ({ label: name || `Channel ${i + 1}`, value: [i] }));
  for (let i = 0; i + 1 < names.length; i += 2) choices.push({ label: `${i + 1} + ${i + 2} (stereo)`, value: [i, i + 1] });
  return choices;
}

export function AudioSettings() {
  const [audio, setAudio] = useState<AudioState | null>(null);
  const [error, setError] = useState('');

  const take = (r: { ok: boolean; error?: string; audio?: unknown }) => {
    if (r.audio) setAudio(r.audio as AudioState);
    setError(r.ok ? '' : (r.error ?? 'That didn’t work'));
  };
  const set = (change: Record<string, unknown>) => void backend.invoke('setAudio', change).then(take);

  useEffect(() => {
    // Keeps up with devices plugged in and pulled out, and the CPU figure.
    let live = true;
    const read = () => void backend.invoke('getAudio').then((r) => live && r.audio && setAudio(r.audio as AudioState));
    read();
    const timer = setInterval(read, 1000);
    return () => {
      live = false;
      clearInterval(timer);
    };
  }, []);

  if (!audio) return <p className="audio__empty">Reading the audio devices…</p>;
  const rate = audio.sampleRate ?? 0;
  const ins = channelChoices(audio.inputChannels);
  const outs = channelChoices(audio.outputChannels);
  const key = (v: number[]) => v.join('+');

  return (
    <div className="audio">
      {audio.types.length > 1 && (
        <Row label="Driver">
          <Pick value={audio.type} options={audio.types.map((t) => ({ label: t, value: t }))} onChange={(type) => set({ type })} />
          {audio.hasControlPanel && (
            <button type="button" className="btn btn--icon" title="Open the driver's own control panel" onClick={() => set({ controlPanel: true })}>
              <SlidersIcon />
              Control panel
            </button>
          )}
        </Row>
      )}
      <Row label="Input">
        <Pick
          value={audio.input}
          options={[{ label: 'None', value: '' }, ...audio.inputs.map((d) => ({ label: d, value: d }))]}
          onChange={(input) => set({ input })}
        />
      </Row>
      {ins.length > 0 && (
        <Row
          label="Input channel"
          hint={audio.inputActive.length > 1 ? 'A pair is a stereo source. For one guitar, choose the single input it’s plugged into.' : undefined}
        >
          <Pick
            value={key(audio.inputActive)}
            options={ins.map((c) => ({ label: c.label, value: key(c.value) }))}
            onChange={(v) => set({ inputChannels: v.split('+').map(Number) })}
          />
        </Row>
      )}
      <Row label="Output">
        <Pick
          value={audio.output}
          options={[{ label: 'None', value: '' }, ...audio.outputs.map((d) => ({ label: d, value: d }))]}
          onChange={(output) => set({ output })}
        />
        <button type="button" className="btn btn--icon" title="Plays a short tone through the outputs" onClick={() => set({ testTone: true })}>
          <VolumeIcon />
          Test
        </button>
      </Row>
      {outs.length > 0 && (
        <Row label="Output channels">
          <Pick
            value={key(audio.outputActive)}
            options={outs.map((c) => ({ label: c.label, value: key(c.value) }))}
            onChange={(v) => set({ outputChannels: v.split('+').map(Number) })}
          />
        </Row>
      )}
      {audio.sampleRates.length > 0 && (
        <Row label="Sample rate">
          <Pick
            value={String(rate)}
            options={audio.sampleRates.map((r) => ({ label: khz(r), value: String(r) }))}
            onChange={(v) => set({ sampleRate: Number(v) })}
          />
        </Row>
      )}
      {audio.bufferSizes.length > 0 && rate > 0 && (
        <Row label="Buffer size">
          <Pick
            value={String(audio.bufferSize)}
            options={audio.bufferSizes.map((b) => ({ label: `${b} samples (${ms(b, rate)})`, value: String(b) }))}
            onChange={(v) => set({ bufferSize: Number(v) })}
          />
        </Row>
      )}
      <Row label="Mute input" hint="Silences the input, for a computer’s own microphone and speakers, which would feed back.">
        <button
          type="button"
          role="switch"
          aria-checked={audio.muteInput}
          aria-label="Mute input"
          className={`prefs__switch${audio.muteInput ? ' is-on' : ''}`}
          onClick={() => set({ muteInput: !audio.muteInput })}
        >
          <span />
        </button>
      </Row>

      {(error || audio.error) && <p className="audio__error">{error || audio.error}</p>}

      <dl className="audio__facts" aria-label="What the device reports">
        <Fact name="Status" value={audio.running ? 'Running' : 'Stopped'} bad={!audio.running} />
        {rate > 0 && audio.bufferSize !== undefined && <Fact name="Buffer" value={`${audio.bufferSize} samples · ${ms(audio.bufferSize, rate)}`} />}
        {rate > 0 && audio.inputLatency !== undefined && (
          <Fact name="Input latency (driver)" value={`${audio.inputLatency} samples · ${ms(audio.inputLatency, rate)}`} />
        )}
        {rate > 0 && audio.outputLatency !== undefined && (
          <Fact name="Output latency (driver)" value={`${audio.outputLatency} samples · ${ms(audio.outputLatency, rate)}`} />
        )}
        {rate > 0 && audio.rigLatency !== undefined && <Fact name="Rig latency" value={`${audio.rigLatency} samples · ${ms(audio.rigLatency, rate)}`} />}
        {audio.bitDepth !== undefined && audio.bitDepth > 0 && <Fact name="Bit depth" value={`${audio.bitDepth} bit`} />}
        {audio.cpu !== undefined && <Fact name="CPU" value={`${(audio.cpu * 100).toFixed(0)}%`} />}
        {audio.xruns !== undefined && audio.xruns >= 0 && <Fact name="Dropouts" value={String(audio.xruns)} bad={audio.xruns > 0} />}
      </dl>

      <h3 className="audio__heading">MIDI inputs</h3>
      {audio.midiInputs.length === 0 && <p className="audio__empty">No MIDI devices are connected.</p>}
      {audio.midiInputs.map((m) => (
        <Row key={m.id} label={m.name}>
          <button
            type="button"
            role="switch"
            aria-checked={m.on}
            aria-label={m.name}
            className={`prefs__switch${m.on ? ' is-on' : ''}`}
            onClick={() => set({ midiInput: { id: m.id, on: !m.on } })}
          >
            <span />
          </button>
        </Row>
      ))}
    </div>
  );
}

function Row({ label, hint, children }: { label: string; hint?: string; children: ReactNode }) {
  return (
    <div className="audio__row">
      <div className="audio__label">
        <span>{label}</span>
        {hint && <small>{hint}</small>}
      </div>
      <div className="audio__control">{children}</div>
    </div>
  );
}

function Pick({ value, options, onChange }: { value: string; options: { label: string; value: string }[]; onChange: (value: string) => void }) {
  // A setting the list doesn't have (a device just unplugged) still shows.
  const known = options.some((o) => o.value === value);
  return (
    <label className="cab-select audio__pick">
      <Dropdown value={value} onChange={(e) => onChange(e.target.value)}>
        {!known && <option value={value}>{value || '—'}</option>}
        {options.map((o) => (
          <option key={o.value} value={o.value}>
            {o.label}
          </option>
        ))}
      </Dropdown>
    </label>
  );
}

function Fact({ name, value, bad }: { name: string; value: string; bad?: boolean }) {
  return (
    <div className={bad ? 'is-bad' : undefined}>
      <dt>{name}</dt>
      <dd>{value}</dd>
    </div>
  );
}
