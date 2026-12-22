// The app's mode (the reference app's top-bar modes): Rig, or in the standalone
// app the Looper, Recorder and Live views.
import { useSyncExternalStore } from 'react';

export type AppMode = 'rig' | 'looper' | 'recorder' | 'live';

let mode: AppMode = 'rig';
const listeners = new Set<() => void>();

export function setMode(next: AppMode) {
  if (next === mode) return;
  mode = next;
  listeners.forEach((fn) => fn());
}

export function useMode(): AppMode {
  return useSyncExternalStore(
    (fn) => {
      listeners.add(fn);
      return () => listeners.delete(fn);
    },
    () => mode,
  );
}
