// The recorder's transport and its project commands.
import { commands } from './host';
import {
  recChanged,
  recCheckpoint,
  recDemo,
  recForgetHistory,
  recNextSource,
  recPlace,
  recProject,
  recSource,
  recSources,
  recSr,
  recStatus,
} from './recorderProject';

export let recOn = false;
let recTake: { start: number; tracks: number[] } | null = null;
let recPlayStart = 0;
let recCountLeft = 0;
export const recTick = (dt: number) => {
  const s = recStatus;
  const beatLen = (60 / recProject.tempo) * recSr;
  if (s.transport === 'countIn') {
    recCountLeft -= dt * recSr;
    s.countIn = Math.max(0, Math.ceil(recCountLeft / beatLen));
    const b = Math.floor((recProject.settings.countInBars * recProject.beatsPerBar * beatLen - recCountLeft) / beatLen);
    if (b !== s.beatCount) {
      s.beatCount = b;
      s.beat = b % recProject.beatsPerBar;
    }
    if (recCountLeft <= 0) {
      s.transport = 'playing';
      recStartTake();
    }
  } else if (s.transport === 'playing') {
    const before = s.position;
    s.position += dt * recSr * recProject.settings.speed;
    const { loop } = recProject;
    if (loop.on && loop.end > loop.start && before < loop.end && s.position >= loop.end) s.position = loop.start + (s.position - loop.end);
    const b = Math.floor(s.position / beatLen);
    if (b !== Math.floor(before / beatLen)) {
      s.beatCount++;
      s.beat = b % recProject.beatsPerBar;
    }
  }
  s.practice = recProject.settings.speed !== 1 || recProject.settings.pitch !== 0;
  const solo = recProject.tracks.some((t) => t.solo);
  s.peaks = recProject.tracks.map((t, k) => {
    if (s.transport !== 'playing') return 0;
    if (s.recording && t.arm) return 0.25 + Math.random() * 0.4;
    const c = t.clips.find((x) => s.position >= x.start && s.position < x.start + x.length);
    if (!c || t.mute || (solo && !t.solo)) return 0;
    const src = recSources.get(c.source);
    const v = (src?.peaks[Math.floor((c.offset + s.position - c.start) / 256)] ?? 0) / 255;
    return v * v * 10 ** ((t.volumeDb + c.gainDb) / 20) * (k === 7 ? 0.8 : 1);
  });
};
const recStartTake = () => {
  const tracks = recProject.tracks.flatMap((t, k) => (t.arm ? [k] : []));
  if (!tracks.length) return;
  recStatus.recording = true;
  recTake = { start: recStatus.position, tracks };
};
const recEndTake = () => {
  if (!recTake) return;
  const { punch } = recProject;
  let from = recTake.start;
  let to = recStatus.position;
  if (punch.on) {
    from = Math.max(from, punch.start);
    to = Math.min(to, punch.end);
  }
  recStatus.recording = false;
  const take = recTake;
  recTake = null;
  if (to - from < 64) return;
  recCheckpoint('Record');
  for (const k of take.tracks) {
    const id = recSource(`Take ${recNextSource}`, to - from, recProject.tracks[k]!.input === 'stereo' ? 2 : 1, (t) => 0.4 + 0.4 * Math.abs(Math.sin(t * 5)));
    recPlace(k, { source: id, start: from, offset: 0, length: to - from, gainDb: 0, fadeIn: 0, fadeOut: 0, curve: 'smooth' });
  }
  recChanged();
};
commands.recorderEnable = () => {
  if (!recOn) {
    recOn = true;
    recDemo();
    recChanged(false);
  }
  return { ok: true, project: structuredClone(recProject) };
};
commands.recorderKeep = () => {
  if (recStatus.recording) return { ok: false, error: "You're already recording this" };
  commands.recorderEnable!({});
  const empty = recProject.tracks.findIndex((t) => !t.clips.length);
  const track = empty < 0 ? recProject.selected : empty;
  const start = recProject.length;
  // Twelve seconds, after another riff that can be dragged out.
  const id = recSource(`Take ${recNextSource}`, 30 * recSr, 1, (t) => (t > 10 && t < 17.9 ? 0 : 0.2 + 0.6 * Math.exp(-(t % 0.4) * 4)));
  recCheckpoint('Keep');
  const clip = recPlace(track, { source: id, start, offset: 18 * recSr, length: 12 * recSr, gainDb: 0, fadeIn: 0, fadeOut: 0, curve: 'smooth' });
  recProject.selected = track;
  Object.assign(recStatus, { transport: 'stopped', position: start });
  recChanged();
  return { ok: true, clip, project: structuredClone(recProject) };
};
commands.recorderView = () => ({ ok: true });
commands.recorder = (a) => {
  const s = recStatus;
  switch (a.op) {
    case 'play':
      if (s.transport === 'stopped') {
        s.transport = 'playing';
        recPlayStart = s.position;
      }
      break;
    case 'stop':
      if (s.transport === 'stopped') s.position = 0;
      else {
        recEndTake();
        s.transport = 'stopped';
        if (recProject.settings.returnToStart) s.position = recPlayStart;
      }
      break;
    case 'playStop':
      return commands.recorder!({ op: s.transport === 'stopped' ? 'play' : 'stop' });
    case 'record':
      if (s.practice) return { ok: false, error: 'Recording is off while the speed or pitch is changed' };
      if (s.transport === 'stopped') {
        recPlayStart = s.position;
        if (recProject.settings.countInBars > 0) {
          s.transport = 'countIn';
          recCountLeft = recProject.settings.countInBars * recProject.beatsPerBar * (60 / recProject.tempo) * recSr;
        } else {
          s.transport = 'playing';
          recStartTake();
        }
      } else if (s.transport === 'countIn') s.transport = 'stopped';
      else if (s.recording) recEndTake();
      else recStartTake();
      break;
    case 'rewind':
      s.position = recProject.loop.on && s.position !== recProject.loop.start ? recProject.loop.start : 0;
      break;
    case 'locate':
      s.position = Math.max(0, Number(a.position) || 0);
      break;
    default:
      return { ok: false, error: 'Unknown transport command' };
  }
  return { ok: true };
};
commands.recorderSet = (a) => {
  for (const key of ['loop', 'punch'] as const)
    if (a[key]) {
      const r = { ...recProject[key], ...(a[key] as object) };
      recProject[key] = { ...r, on: !!r.on && r.end > r.start };
    }
  const st = recProject.settings as unknown as Record<string, unknown>;
  for (const key of Object.keys(recProject.settings)) if (key in a) st[key] = a[key];
  recProject.settings.speed = Math.min(2, Math.max(0.5, recProject.settings.speed));
  if (typeof a.beatsPerBar === 'number') recProject.beatsPerBar = a.beatsPerBar;
  recChanged();
  return { ok: true };
};
commands.recorderTrack = (a) => {
  const t = recProject.tracks[Number(a.track ?? recProject.selected)];
  if (!t) return { ok: false, error: 'No such track' };
  for (const key of ['name', 'volumeDb', 'pan', 'mute', 'solo', 'arm', 'input', 'eq', 'rigBypass'] as const)
    if (key in a) (t as unknown as Record<string, unknown>)[key] = a[key];
  recChanged();
  return { ok: true };
};
commands.recorderSelect = (a) => {
  recProject.selected = Math.min(7, Math.max(0, Number(a.track) || 0));
  recChanged(false);
  return { ok: true };
};
commands.recorderPeaks = (a) => {
  const s = recSources.get(String(a.source));
  if (!s) return { ok: false, error: 'No such audio' };
  let binary = '';
  for (let i = 0; i < s.peaks.length; i += 0x8000) binary += String.fromCharCode(...s.peaks.subarray(i, i + 0x8000));
  return { ok: true, step: 256, peaks: btoa(binary) };
};
commands.recorderNew = () => {
  recProject.tracks.forEach((t, k) => Object.assign(t, { clips: [], name: `Track ${k + 1}`, arm: false, mute: false, solo: false, rigBypass: false }));
  Object.assign(recProject, {
    name: 'Untitled',
    modified: false,
    saved: false,
    loop: { start: 0, end: 0, on: false },
    punch: { start: 0, end: 0, on: false },
  });
  recForgetHistory();
  recStatus.position = 0;
  recChanged(false);
  return { ok: true };
};
for (const name of ['recorderOpen', 'recorderSave', 'recorderImport', 'recorderBounce', 'recorderUploadBegin'])
  commands[name] = () => ({ ok: false, error: 'Files need the app (the browser preview has no disk access)' });
commands.recorderCheckpoint = () => {
  recCheckpoint('Edit');
  return { ok: true };
};
