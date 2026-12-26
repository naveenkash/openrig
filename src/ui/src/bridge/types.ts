// Shapes of the data the C++ UiController sends (src/app/RigView.cpp and src/app/commands/).

export type ParamKind = 'continuous' | 'toggle' | 'choice';

export interface ParamInfo {
  id: string;
  name: string;
  min: number;
  max: number;
  default: number;
  value: number;
  unit: string;
  kind: ParamKind;
  skew: number;
  choices?: string[];
}

export type Category = 'stomp' | 'amp' | 'cab' | 'rack' | 'capture' | 'utility';

export interface NodeStatus {
  status?: 'empty' | 'loading' | 'ready' | 'failed';
  error?: string;
  file?: string;
  [key: string]: unknown;
}

export interface NodeInfo {
  id: number;
  type: string;
  name: string;
  category: Category;
  group: string;
  bypass: boolean;
  params: ParamInfo[];
  status: NodeStatus;
}

export type ZoneRole = 'stomps' | 'amp' | 'cab' | 'inserts';
// Where a zone sits in the chain (src/engine/Rig.h, ZoneStage).
export type ZoneStage = 'pre' | 'split' | 'branch' | 'di' | 'master';
export type ChainType = 'single' | 'split2' | 'split3' | 'parallel';

export interface ZoneInfo {
  id: string;
  label: string;
  role: ZoneRole;
  capacity: number;
  branch: number;
  stage: ZoneStage;
  // Pre zones in Parallel: 0 = left input, 1 = right. Branch zones: the branch.
  lane: number;
  nodes: number[];
}

export interface GlobalParam {
  id: string;
  name: string;
  min: number;
  max: number;
  default: number;
  value: number;
  unit: string;
}

export interface RigSnapshot {
  revision: number;
  chainType: ChainType;
  zones: ZoneInfo[];
  // The mixer where the branches meet: a node outside the zones.
  mixer: { id: number; type: string };
  nodes: Record<string, NodeInfo>;
  globals: GlobalParam[];
  latency: number;
  tempo: number; // the app's BPM (the host's tempo wins in a plugin)
  sampleRate: number;
  isStandalone: boolean;
  version: string; // the app's own, for About
  session: Session;
}

// Preset tags and text (src/presets/Preset.h).
export interface PresetInfo {
  name: string;
  author: string;
  description: string;
  tags: { instrument: string; style: string[]; character: string[]; other: string[] };
  tempo?: number;
}

export interface PresetSummary extends PresetInfo {
  id: string; // "factory/..." or "user/..."
  factory: boolean;
  gear: string[];
}

export interface TagVocabulary {
  instrument: string[];
  style: string[];
  character: string[];
}

// The current preset, A/B and undo state.
export interface Session {
  preset: { id: string; name: string; modified: boolean; info: PresetInfo };
  ab: 0 | 1;
  undo: { can: boolean; label: string };
  redo: { can: boolean; label: string };
  error: string;
  imported: ImportReport;
}

// What a preset from another program (.ngrr, .at5p) became when it was
// translated to OpenRig's gear (src/presets/ImportReport.h). Sent once after
// such an import; an empty name means there is nothing to report.
export interface ImportReport {
  name: string;
  lines: ImportLine[];
}

export interface ImportLine {
  kind: 'carried' | 'substituted' | 'skipped' | 'note';
  source: string; // its name in the file
  text: string; // the whole line as one sentence
  // The same line in parts. Any may be missing or empty.
  target?: string; // the OpenRig gear it became
  where?: string; // "Path A", when there is more than one path
  detail?: string; // why it was left out, or what kind of match it is
  carried?: string[]; // settings taken from the file
  missed?: string[]; // settings that have no place here
  off?: boolean; // switched off in the file, and so here
}

// A tone match on its way, and then what it found.
export type ToneMatchEvent =
  | { state: 'working'; file: string; progress: number } // 0 to 1
  | { state: 'failed'; file: string; error: string }
  | {
      state: 'done';
      file: string;
      amp: string;
      gain: number;
      cab: string;
      eq: boolean; // a Graphic EQ was added
      difference: number; // dB, between the two curves
      recording: number[]; // dB in third octaves from 100 Hz to 10 kHz
      rig: number[];
    };

export interface GearInfo {
  type: string;
  name: string;
  category: Category;
  group: string;
  description: string;
  basedOn: string; // the real product its circuit follows; '' for our own designs
  params?: Omit<ParamInfo, 'value'>[];
  // A fresh block's status: fixed facts such as a cab's cone count.
  traits?: NodeStatus;
}

export interface ValuesEvent {
  nodes?: Record<string, { bypass?: boolean; params?: Record<string, number>; status?: NodeStatus }>;
  globals?: Record<string, number>;
  latency?: number;
  tempo?: number;
  session?: DeepPartial<Session>;
}

export type DeepPartial<T> = { [K in keyof T]?: T[K] extends object ? (T[K] extends unknown[] ? T[K] : DeepPartial<T[K]>) : T[K] };

export interface MetersEvent {
  in: [number, number];
  out: [number, number];
  // The mixer's strips, post-fader peaks: branches A..C, then the DI.
  mixer?: [number, number, number, number];
  // Each cab room's mic 1, mic 2 and room levels, by the cab's node id.
  cabs?: Record<string, [number, number, number]>;
  // Present while the tuner is on or its view is open.
  tuner?: TunerReading;
  // Present while the scope panel is open.
  scope?: ScopeReading;
  // Counts every MIDI message received: the activity light.
  midi?: number;
  // Present once the looper is on.
  looper?: LooperStatus;
  // Present once the recorder is on.
  recorder?: RecorderStatus;
  // Present while Live Mode is open.
  live?: LiveMeters;
}

// The recorder (F22; src/recorder). Times are in samples at the project's
// sample rate.
export type FadeCurve = 'linear' | 'smooth' | 'fast' | 'slow';
export type RecInput = 'left' | 'right' | 'stereo';

export interface RecClip {
  id: number;
  source: string;
  start: number;
  offset: number; // into the source
  length: number;
  gainDb: number;
  fadeIn: number;
  fadeOut: number;
  curve: FadeCurve;
}

export interface RecTrack {
  name: string;
  volumeDb: number;
  pan: number;
  mute: boolean;
  solo: boolean;
  arm: boolean;
  input: RecInput;
  eq: [number, number, number];
  rigBypass: boolean;
  rigName: string;
  clips: RecClip[];
}

export interface RecRegion {
  start: number;
  end: number;
  on: boolean;
}

export interface RecSettings {
  metronome: boolean;
  metronomeVolume: number;
  countInBars: number;
  speed: number;
  pitch: number;
  masterDb: number;
  returnToStart: boolean;
  snap: boolean;
}

export interface RecProject {
  name: string;
  modified: boolean;
  saved: boolean;
  folder: string;
  sampleRate: number;
  rateOk: boolean;
  deviceRate: number;
  tempo: number;
  beatsPerBar: number;
  selected: number;
  loop: RecRegion;
  punch: RecRegion;
  settings: RecSettings;
  tracks: RecTrack[];
  sources: Record<string, { name: string; length: number; channels: number }>;
  length: number;
  canUndo: boolean;
  canRedo: boolean;
  undoLabel: string;
  redoLabel: string;
  hasClipboard: boolean;
}

export interface RecorderStatus {
  transport: 'stopped' | 'countIn' | 'playing';
  recording: boolean;
  practice: boolean;
  position: number;
  countIn: number;
  beat: number;
  beatCount: number;
  peaks: number[];
  frozen: number[]; // 1 when the track plays with its current rig
}

// The looper (F21; src/engine/Looper.h). Times are in seconds.
export type LoopState = 'empty' | 'countIn' | 'recording' | 'playing' | 'overdubbing' | 'stopped';
export type LoopMode = 'recOdPlay' | 'recPlayOd';

export interface LoopTrack {
  state: LoopState;
  mode: LoopMode;
  length: number;
  position: number;
  canUndo: boolean;
  canRedo: boolean;
  stopPending: boolean;
  peak: number;
  volume: number; // linear
}

export interface LooperStatus {
  ready: boolean;
  tracks: [LoopTrack, LoopTrack];
  cycle: number; // the first loop's length, 0 if none
  beat: number; // the metronome's latest beat in the bar, -1 if off
  beatCount: number;
  countIn: number; // beats left in the count-in
  loopBpm: number; // > 0: the metronome is locked to the loop at this tempo
  maxSeconds: number;
  master: number;
  stopMode: 'atEnd' | 'sudden';
  metronome: boolean;
  metronomeMute: boolean;
  metronomeVolume: number;
  countInBars: number;
  beatsPerBar: number;
}

// Tuner settings (F20 Advanced; src/engine/Tuner.h).
export interface TunerSettings {
  reference: number; // A4, 415-466 Hz
  transpose: number; // semitones, -12..12
  temperament: number; // index into TEMPERAMENTS
  root: number; // pitch class of the temperament's root, 0 = C
}

// MIDI control (F24; src/engine/Midi.h).
export type MidiTargetKind = 'param' | 'bypass' | 'global' | 'command' | 'slot' | 'pedal';

export interface MidiBinding {
  target: MidiTargetKind;
  node?: number; // param, bypass
  id?: string; // param id, global id, command id, or 'wah' / 'volume'
  slot?: number; // stomp slot 1-12
  cc: number;
  channel: number; // 0 = any
  min: number; // percent of the target's range
  max: number;
  curve: number; // 0-10, 5 = linear
  latch: boolean; // footswitch: each press flips
}

// One of the sixteen host automation parameters ("Param 1" is slot 0) and
// the control it drives: a block's parameter, or its on/off.
export interface HostBinding {
  slot: number;
  node: number;
  id?: string;
  bypass?: boolean;
}

export interface MidiState {
  global: MidiBinding[];
  preset: MidiBinding[];
  automation?: HostBinding[];
  hosted?: boolean; // running in a host, so automation can be assigned
  programs: Record<string, string>; // program number -> preset id
  programChannel: number; // 0 = any
  learning: boolean;
  live?: LiveProfile;
}

// Live Mode (F23; src/engine/Live.h).
export type LiveModeName = 'preset' | 'stomp' | 'tuner' | 'tap' | 'looper';

export interface LiveProfile {
  switches: { kind: 'cc' | 'program'; number: number }[];
  channel: number; // 0 = any
  momentary: boolean;
  holds: boolean;
  holdMs: number;
  expressionCc: number; // -1: none
  expressionMin: number;
  expressionMax: number;
  expressionTarget: 'auto' | 'wah' | 'volume' | 'off';
}

export interface LiveSlot {
  program: number;
  id: string;
  name: string;
  missing: boolean;
  current: boolean;
}

export interface LiveState {
  mode: LiveModeName;
  baseMode: LiveModeName;
  gestures: boolean;
  bank: number;
  banks: number;
  setList: number; // presets in the set list
  slots: LiveSlot[];
  stomps: { node: number; name: string; type: string; on: boolean }[];
  chain: { node: number; name: string; category: string; on: boolean }[];
  expression: { node: number; name: string; value: number } | null;
  presetName: string;
  modified: boolean;
  learning: number; // -1, a switch 0-3, or 4 for the expression pedal
  calibrating: boolean;
  tempo: number;
}

export interface LiveMeters {
  down: boolean[];
  expression: number; // the pedal's raw CC value, -1 before it moves
}

// What goes in and comes out, for the scope panel. The lists are empty until
// there is enough audio to show.
export type ScopeReading = { running: boolean; in: number[]; out: number[] } & (
  | {
      view: 'wave'; // ten-thousandths of full scale, left to right
      ms: number; // how long the window is
      shift: number; // how far into the first point the window starts, 0..1 points or so
    }
  | {
      view: 'spectrum'; // tenths of a dB
      hz: [number, number]; // the ends, evenly spaced in octaves between them
    }
);

export interface TunerReading {
  on: boolean;
  mute: boolean;
  active: boolean; // audio is arriving
  pitched: boolean; // a steady note was found; the fields below are set
  level: number;
  hz?: number;
  note?: string; // "C", "C#", ... "B"
  octave?: number;
  cents?: number; // -50..+50, in the chosen temperament
  target?: number; // the note's exact pitch, Hz
  // The strobe: two periods of the input folded at the target pitch, 64
  // bins, peak-normalised; still when in tune, drifting right when sharp.
  strobe?: number[];
}

export interface CommandResult {
  ok: boolean;
  error?: string;
  [key: string]: unknown;
}
