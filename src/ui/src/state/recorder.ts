// The recorder's project (F22), sent whole by the C++ side whenever it
// changes, plus what only the UI keeps: the selected clips, the zoom, the
// tool and waveform overviews.
import { useSyncExternalStore } from 'react';
import { backend } from '../bridge/backend';
import type { RecProject } from '../bridge/types';

export { beatSamples, clipAt, fadeGain, formatPosition } from './recTime';

export type RecTool = 'pointer' | 'split';

interface Store {
  project: RecProject | null;
  startError: string; // why it couldn't be switched on
  selection: number[]; // clip ids
  pxPerSecond: number;
  tool: RecTool;
  timeDisplay: 'bars' | 'time';
  tracksOpen: boolean; // the tracks, or the selected track's chain
  peaksVersion: number; // bumps when an overview arrives
}

let store: Store = { project: null, startError: '', selection: [], pxPerSecond: 40, tool: 'pointer', timeDisplay: 'bars', tracksOpen: true, peaksVersion: 0 };
const listeners = new Set<() => void>();
const emit = () => listeners.forEach((fn) => fn());

export function update(change: Partial<Store>) {
  store = { ...store, ...change };
  emit();
}

function accept(project: RecProject) {
  // Drop selected clips that are gone.
  const ids = new Set(project.tracks.flatMap((t) => t.clips.map((c) => c.id)));
  update({ project, selection: store.selection.filter((id) => ids.has(id)) });
}

backend.on('recorder', (payload) => accept(payload as RecProject));

export async function enableRecorder() {
  const r = await backend.invoke('recorderEnable');
  update({ startError: r.ok ? '' : (r.error ?? 'The recorder could not start') });
  if (r.ok) accept(r.project as RecProject);
}

// "Keep that!" made this clip: show it.
export function showKept(project: RecProject, clip: number) {
  accept(project);
  update({ selection: [clip], tracksOpen: true });
}

function subscribe(fn: () => void) {
  listeners.add(fn);
  return () => listeners.delete(fn);
}

export function useRecorder(): Store {
  return useSyncExternalStore(subscribe, () => store);
}

export const recorderStore = () => store;

// ---- Waveform overviews: one byte per `step` samples (the square root of
// the peak, 0 to 255), fetched once per source.
const peaks = new Map<string, { step: number; data: Uint8Array } | 'loading'>();

export function peaksFor(source: string): { step: number; data: Uint8Array } | null {
  const have = peaks.get(source);
  if (have === 'loading') return null;
  if (have) return have;
  peaks.set(source, 'loading');
  void backend.invoke('recorderPeaks', { source }).then((r) => {
    if (!r.ok) {
      peaks.delete(source);
      return;
    }
    const bytes = atob(String(r.peaks));
    const data = new Uint8Array(bytes.length);
    for (let i = 0; i < bytes.length; ++i) data[i] = bytes.charCodeAt(i);
    peaks.set(source, { step: Number(r.step) || 256, data });
    update({ peaksVersion: store.peaksVersion + 1 });
  });
  return null;
}

// ---- Errors from commands show in the recorder for a few seconds.
let errorSink: (message: string) => void = () => {};
export function onRecorderError(fn: (message: string) => void) {
  errorSink = fn;
}
export function report<T extends { ok: boolean; error?: string }>(r: T): T {
  if (!r.ok && r.error) errorSink(r.error);
  return r;
}

// ---- Commands.
export const rec = {
  transport: (op: string, position?: number) => backend.invoke('recorder', { op, position }),
  set: (change: Record<string, unknown>) => backend.invoke('recorderSet', change),
  track: (track: number, change: Record<string, unknown>) => backend.invoke('recorderTrack', { track, ...change }),
  select: (track: number) => backend.invoke('recorderSelect', { track }),
  edit: (op: string, args: Record<string, unknown> = {}) => backend.invoke('recorderEdit', { op, ...args }),
  undo: () => backend.invoke('recorderUndo'),
  redo: () => backend.invoke('recorderRedo'),
};

// Sends a dropped file to the C++ side in pieces, then imports it.
export async function uploadFile(file: File, track: number, at: number): Promise<string> {
  if (file.size > 1024 * 1024 * 1024) return 'The file is over 1 GB';
  const begin = await backend.invoke('recorderUploadBegin', { name: file.name });
  if (!begin.ok) return begin.error ?? 'Import failed';
  const token = begin.token;
  const piece = 768 * 1024; // a multiple of 3, so pieces encode on their own
  for (let at0 = 0; at0 < file.size; at0 += piece) {
    const bytes = new Uint8Array(await file.slice(at0, at0 + piece).arrayBuffer());
    let binary = '';
    for (let i = 0; i < bytes.length; i += 0x8000) binary += String.fromCharCode(...bytes.subarray(i, i + 0x8000));
    const r = await backend.invoke('recorderUploadChunk', { token, data: btoa(binary) });
    if (!r.ok) return r.error ?? 'Import failed';
  }
  const end = await backend.invoke('recorderUploadEnd', { token, track, at });
  return end.ok ? '' : (end.error ?? 'Import failed');
}
