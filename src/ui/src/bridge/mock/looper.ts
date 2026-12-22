// The looper (F21): a simulation good enough to design with.
import type { LoopTrack, LooperStatus } from '../types';
import { commands } from './host';
import { tempo } from './rig';

export let looperOn = false;
export const looper: LooperStatus = {
  ready: true,
  tracks: [0, 1].map(() => ({
    state: 'empty',
    mode: 'recOdPlay',
    length: 0,
    position: 0,
    canUndo: false,
    canRedo: false,
    stopPending: false,
    peak: 0,
    volume: 1,
  })) as [LoopTrack, LoopTrack],
  cycle: 0,
  beat: -1,
  beatCount: 0,
  countIn: 0,
  loopBpm: 0,
  maxSeconds: 180,
  master: 1,
  stopMode: 'atEnd',
  metronome: false,
  metronomeMute: false,
  metronomeVolume: 0.5,
  countInBars: 1,
  beatsPerBar: 4,
};
let looperClock = 0;
let countInLeft = 0;
let countInTrack = -1;
export const tickLooper = (dt: number) => {
  looperClock += dt;
  const beat = 60 / (looper.loopBpm || tempo);
  if (looper.metronome) {
    const b = Math.floor(looperClock / beat);
    if (b !== looper.beatCount) {
      looper.beatCount = b;
      looper.beat = b % looper.beatsPerBar;
    }
  } else looper.beat = -1;
  if (countInTrack >= 0) {
    countInLeft -= dt;
    looper.countIn = Math.max(0, Math.ceil(countInLeft / beat));
    if (countInLeft <= 0) {
      looper.tracks[countInTrack]!.state = 'recording';
      looper.tracks[countInTrack]!.length = 0;
      countInTrack = -1;
      looper.countIn = 0;
    }
  }
  for (const t of looper.tracks) {
    if (t.state === 'recording') {
      t.length += dt;
      t.position = t.length;
      t.peak = 0.3 + Math.random() * 0.3;
    } else if (t.state === 'playing' || t.state === 'overdubbing') {
      const before = t.position;
      t.position = (t.position + dt) % t.length;
      if (t.stopPending && t.position < before) {
        t.state = 'stopped';
        t.stopPending = false;
      }
      t.peak = (t.state === 'overdubbing' ? 0.5 : 0.35) * (0.6 + 0.4 * Math.abs(Math.sin(looperClock * 7))) * t.volume;
    } else t.peak = 0;
  }
};
const closeLoop = (k: number) => {
  const t = looper.tracks[k]!;
  const other = looper.tracks[1 - k]!;
  if (other.length > 0 && looper.cycle > 0 && other.state !== 'empty' && other.state !== 'recording') {
    t.length = Math.max(1, Math.round(t.length / looper.cycle)) * looper.cycle;
  } else if (looper.metronome) {
    const beat = 60 / tempo;
    t.length = Math.max(1, Math.round(t.length / beat)) * beat;
    looper.loopBpm = tempo;
  }
  if (looper.cycle === 0) looper.cycle = t.length;
  t.position = 0;
  t.canUndo = true;
  t.canRedo = false;
  t.state = t.mode === 'recOdPlay' ? 'overdubbing' : 'playing';
};
const looperPress = (k: number) => {
  const t = looper.tracks[k]!;
  switch (t.state) {
    case 'empty':
      if (looper.metronome && looper.countInBars > 0 && looper.cycle === 0) {
        t.state = 'countIn';
        countInTrack = k;
        countInLeft = looper.countInBars * looper.beatsPerBar * (60 / tempo);
        looperClock = 0;
      } else {
        t.state = 'recording';
        t.length = 0;
      }
      break;
    case 'countIn':
      t.state = 'empty';
      countInTrack = -1;
      break;
    case 'recording':
      closeLoop(k);
      break;
    case 'overdubbing':
      t.state = 'playing';
      break;
    case 'playing':
      t.state = 'overdubbing';
      t.canUndo = true;
      t.canRedo = false;
      break;
    case 'stopped':
      t.state = 'playing';
      t.position = 0;
      break;
  }
};
const looperStop = (k: number) => {
  const t = looper.tracks[k]!;
  if (t.state === 'recording') closeLoop(k);
  if (t.state === 'overdubbing') t.state = 'playing';
  if (t.state === 'playing') {
    if (looper.stopMode === 'sudden') t.state = 'stopped';
    else t.stopPending = true;
  }
  if (t.state === 'countIn') looperPress(k);
};
const looperClear = (k: number) => {
  const t = looper.tracks[k]!;
  Object.assign(t, { state: 'empty', length: 0, position: 0, canUndo: false, canRedo: false, stopPending: false });
  if (looper.tracks.every((x) => x.state === 'empty')) {
    looper.cycle = 0;
    looper.loopBpm = 0;
  }
};

commands.looperEnable = () => {
  looperOn = true;
  const saved = JSON.parse(localStorage.getItem('openrig.settings') ?? '{}').looper ?? {};
  commands.setLooper!(saved);
  return { ok: true, looper: structuredClone(looper) };
};
commands.looper = (a) => {
  const k = Number(a.track) === 1 ? 1 : 0;
  switch (a.op) {
    case 'press':
      looperPress(k);
      break;
    case 'stop':
      looperStop(k);
      break;
    case 'undo': {
      const t = looper.tracks[k]!;
      if (t.state === 'recording' || t.state === 'countIn') looperClear(k);
      else if (t.canUndo) {
        t.canUndo = false;
        t.canRedo = true;
        if (t.state === 'overdubbing') t.state = 'playing';
      }
      break;
    }
    case 'redo': {
      const t = looper.tracks[k]!;
      if (t.canRedo) {
        t.canRedo = false;
        t.canUndo = true;
      }
      break;
    }
    case 'clear':
      looperClear(k);
      break;
    case 'clearAll':
      looperClear(0);
      looperClear(1);
      break;
    case 'playAll':
      for (const t of looper.tracks) if (t.state === 'stopped') Object.assign(t, { state: 'playing', position: 0 });
      break;
    case 'stopAll':
      looperStop(0);
      looperStop(1);
      break;
    case 'playStop':
      if (looper.tracks.some((t) => ['playing', 'overdubbing', 'recording'].includes(t.state))) commands.looper!({ op: 'stopAll' });
      else commands.looper!({ op: 'playAll' });
      break;
    default:
      return { ok: false, error: 'Unknown looper command' };
  }
  return { ok: true };
};
commands.setLooper = (a) => {
  if (Array.isArray(a.volume)) a.volume.forEach((v, i) => i < 2 && (looper.tracks[i]!.volume = Number(v)));
  if (Array.isArray(a.modes)) a.modes.forEach((m, i) => i < 2 && (looper.tracks[i]!.mode = m === 'recPlayOd' ? 'recPlayOd' : 'recOdPlay'));
  for (const key of ['master', 'metronomeVolume', 'countInBars', 'beatsPerBar', 'maxSeconds'] as const)
    if (typeof a[key] === 'number') looper[key] = a[key] as number;
  for (const key of ['metronome', 'metronomeMute'] as const) if (typeof a[key] === 'boolean') looper[key] = a[key] as boolean;
  if (a.stopMode === 'sudden' || a.stopMode === 'atEnd') looper.stopMode = a.stopMode;
  const all = JSON.parse(localStorage.getItem('openrig.settings') ?? '{}');
  all.looper = { ...all.looper, ...a };
  localStorage.setItem('openrig.settings', JSON.stringify(all));
  return { ok: true, looper: structuredClone(looper) };
};
commands.exportLoop = () => ({ ok: false, error: 'Exporting needs the app (the browser preview makes no sound)' });
