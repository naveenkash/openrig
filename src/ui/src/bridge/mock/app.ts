// The app's settings and a pretend audio interface.
import { commands } from './host';

// Settings persist in the browser's storage while developing.
// A pretend interface, so the Audio & MIDI page can be tried in a browser.
const audio = {
  types: ['CoreAudio'],
  type: 'CoreAudio',
  inputs: ['USB Interface', 'Built-in Microphone'],
  outputs: ['USB Interface', 'Built-in Speakers'],
  input: 'USB Interface',
  output: 'USB Interface',
  running: true,
  sampleRates: [44100, 48000, 88200, 96000],
  bufferSizes: [32, 64, 128, 256, 512, 1024],
  sampleRate: 48000,
  bufferSize: 128,
  inputChannels: ['Input 1', 'Input 2'],
  outputChannels: ['Main L', 'Main R', 'Line 3', 'Line 4'],
  inputActive: [0],
  outputActive: [0, 1],
  inputLatency: 38,
  outputLatency: 52,
  bitDepth: 24,
  xruns: 0,
  cpu: 0.08,
  hasControlPanel: false,
  rigLatency: 3,
  muteInput: false,
  error: '',
  midiInputs: [
    { id: 'fc', name: 'Foot Controller', on: true },
    { id: 'kb', name: 'USB Keyboard', on: false },
  ],
};
const audioState = () => ({ ok: true, audio: { ...audio, unusedInterface: audio.input === 'Built-in Microphone' ? 'USB Interface' : '' } });
commands.getAudio = audioState;
commands.setAudio = (a) => {
  const midi = a.midiInput as { id: string; on: boolean } | undefined;
  if (midi) audio.midiInputs = audio.midiInputs.map((m) => (m.id === midi.id ? { ...m, on: midi.on } : m));
  for (const k of ['input', 'output', 'sampleRate', 'bufferSize', 'muteInput', 'type'] as const) if (k in a) (audio as Record<string, unknown>)[k] = a[k];
  if (Array.isArray(a.inputChannels)) audio.inputActive = a.inputChannels as number[];
  if (Array.isArray(a.outputChannels)) audio.outputActive = a.outputChannels as number[];
  return audioState();
};
commands.getSettings = () => ({ ok: true, settings: JSON.parse(localStorage.getItem('openrig.settings') ?? '{}') });
commands.setSetting = (args) => {
  const all = JSON.parse(localStorage.getItem('openrig.settings') ?? '{}');
  all[String(args.key)] = args.value;
  localStorage.setItem('openrig.settings', JSON.stringify(all));
  return { ok: true };
};
