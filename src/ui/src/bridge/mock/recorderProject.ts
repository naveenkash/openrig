// The recorder's project: its tracks, clips and undo history, with a demo song.
import type { RecClip, RecProject, RecorderStatus } from '../types';
import { commands, emit } from './host';

// The recorder (F22): a simulation with a demo song, to design with.
export const recSr = 48000;
const recTrackNames = ['Rhythm L', 'Rhythm R', 'Lead', 'Bass', 'Track 5', 'Track 6', 'Track 7', 'Backing'];
export const recProject: RecProject = {
  name: 'Demo Song',
  modified: false,
  saved: false,
  folder: '',
  sampleRate: recSr,
  rateOk: true,
  deviceRate: recSr,
  tempo: 120,
  beatsPerBar: 4,
  selected: 0,
  loop: { start: 0, end: 0, on: false },
  punch: { start: 0, end: 0, on: false },
  settings: { metronome: false, metronomeVolume: 0.5, countInBars: 0, speed: 1, pitch: 0, masterDb: 0, returnToStart: false, snap: true },
  tracks: recTrackNames.map((name, k) => ({
    name,
    volumeDb: 0,
    pan: 0,
    mute: false,
    solo: false,
    arm: false,
    input: 'left',
    eq: [0, 0, 0],
    rigBypass: k === 7,
    rigName: 'Default Rig',
    clips: [],
  })),
  sources: {},
  length: 0,
  canUndo: false,
  canRedo: false,
  undoLabel: '',
  redoLabel: '',
  hasClipboard: false,
};
export const recSources = new Map<string, { name: string; length: number; channels: number; peaks: Uint8Array }>();
let recNextClip = 1;
export let recNextSource = 1;
let recUndo: { clips: RecClip[][]; label: string }[] = [];
let recRedo: { clips: RecClip[][]; label: string }[] = [];
export let recClipboard: (RecClip & { rel: number })[] = [];
export const recStatus: RecorderStatus = {
  transport: 'stopped',
  recording: false,
  practice: false,
  position: 0,
  countIn: 0,
  beat: -1,
  beatCount: 0,
  peaks: Array(8).fill(0),
  frozen: Array(8).fill(1),
};
export const recSource = (name: string, length: number, channels: number, shape: (t: number) => number) => {
  const id = `s${recNextSource++}`;
  const peaks = new Uint8Array(Math.ceil(length / 256));
  for (let i = 0; i < peaks.length; ++i) peaks[i] = Math.max(0, Math.min(255, Math.round(255 * shape((i * 256) / recSr) * (0.75 + 0.25 * Math.random()))));
  recSources.set(id, { name, length, channels, peaks });
  return id;
};
const recCarve = (k: number, from: number, to: number) => {
  const out: RecClip[] = [];
  for (const c of recProject.tracks[k]!.clips) {
    const end = c.start + c.length;
    if (end <= from || c.start >= to) {
      out.push(c);
      continue;
    }
    if (c.start < from) out.push({ ...c, length: from - c.start, fadeOut: Math.min(c.fadeOut, from - c.start) });
    if (end > to) {
      const cut = to - c.start;
      out.push({ ...c, id: c.start < from ? recNextClip++ : c.id, start: to, offset: c.offset + cut, length: c.length - cut, fadeIn: 0 });
    }
  }
  recProject.tracks[k]!.clips = out.sort((a, b) => a.start - b.start);
};
export const recPlace = (k: number, c: Omit<RecClip, 'id'> & { id?: number }) => {
  const clip = { ...c, id: c.id || recNextClip++, start: Math.max(0, c.start) } as RecClip;
  recCarve(k, clip.start, clip.start + clip.length);
  recProject.tracks[k]!.clips.push(clip);
  recProject.tracks[k]!.clips.sort((a, b) => a.start - b.start);
  return clip.id;
};
export const recFind = (id: number) => {
  for (let k = 0; k < 8; ++k) {
    const c = recProject.tracks[k]!.clips.find((x) => x.id === id);
    if (c) return { k, c };
  }
  return null;
};
export const recRemove = (id: number) => {
  for (const t of recProject.tracks) t.clips = t.clips.filter((c) => c.id !== id);
};
export const recSnapshot = () => recProject.tracks.map((t) => t.clips.map((c) => ({ ...c })));
export const recCheckpoint = (label: string) => {
  recPushUndo(recSnapshot(), label);
};
export const recChanged = (edit = true) => {
  if (edit) recProject.modified = true;
  recProject.sources = Object.fromEntries([...recSources].map(([id, s]) => [id, { name: s.name, length: s.length, channels: s.channels }]));
  recProject.length = Math.max(0, ...recProject.tracks.flatMap((t) => t.clips.map((c) => c.start + c.length)));
  recProject.canUndo = recUndo.length > 0;
  recProject.canRedo = recRedo.length > 0;
  recProject.undoLabel = recUndo.at(-1)?.label ?? '';
  recProject.redoLabel = recRedo.at(-1)?.label ?? '';
  recProject.hasClipboard = recClipboard.length > 0;
  emit('recorder', structuredClone(recProject));
};
export const recDemo = () => {
  const beat = recSr / 2;
  const backing = recSource('Backing Track', 64 * beat, 2, (t) => 0.55 + 0.25 * Math.abs(Math.sin(t * Math.PI * 2)) * (t % 2 < 0.1 ? 1.4 : 1));
  recPlace(7, { source: backing, start: 0, offset: 0, length: 64 * beat, gainDb: -3, fadeIn: 0, fadeOut: beat * 2, curve: 'smooth' });
  const riff = recSource('Take 1', 32 * beat, 1, (t) => (t % 0.5 < 0.06 ? 0.9 : 0.45 * Math.exp(-(t % 0.5) * 3)));
  recPlace(0, { source: riff, start: 8 * beat, offset: 0, length: 32 * beat, gainDb: 0, fadeIn: 0, fadeOut: 0, curve: 'smooth' });
  const riff2 = recSource('Take 2', 32 * beat, 1, (t) => (t % 0.5 < 0.05 ? 0.85 : 0.4 * Math.exp(-(t % 0.5) * 2.5)));
  recPlace(1, { source: riff2, start: 8 * beat, offset: 0, length: 32 * beat, gainDb: 0, fadeIn: 0, fadeOut: 0, curve: 'smooth' });
  recProject.tracks[0]!.pan = -0.8;
  recProject.tracks[1]!.pan = 0.8;
  const lead = recSource('Take 3', 16 * beat, 1, (t) => 0.5 + 0.35 * Math.sin(t * 3) ** 2);
  recPlace(2, { source: lead, start: 24 * beat, offset: 0, length: 16 * beat, gainDb: 2, fadeIn: beat / 2, fadeOut: beat, curve: 'smooth' });
  recProject.loop = { start: 24 * beat, end: 40 * beat, on: false };
};

export function recPushUndo(clips: RecClip[][], label: string) {
  recUndo = [...recUndo, { clips, label }].slice(-100);
  recRedo = [];
}
export function recForgetHistory() {
  recUndo = [];
  recRedo = [];
}
export function recCopy(clips: typeof recClipboard) {
  recClipboard = clips;
}
export const recNewClipId = () => recNextClip++;
commands.recorderUndo = () => {
  const step = recUndo.at(-1);
  if (!step) return { ok: false, error: 'Nothing to undo' };
  recRedo = [...recRedo, { clips: recSnapshot(), label: step.label }];
  recUndo = recUndo.slice(0, -1);
  recProject.tracks.forEach((t, k) => (t.clips = step.clips[k]!));
  recChanged();
  return { ok: true };
};
commands.recorderRedo = () => {
  const step = recRedo.at(-1);
  if (!step) return { ok: false, error: 'Nothing to redo' };
  recUndo = [...recUndo, { clips: recSnapshot(), label: step.label }];
  recRedo = recRedo.slice(0, -1);
  recProject.tracks.forEach((t, k) => (t.clips = step.clips[k]!));
  recChanged();
  return { ok: true };
};
