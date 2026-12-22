// Meter levels arrive 30 times a second. They live outside React state so
// only the meters re-render.
import { useSyncExternalStore } from 'react';
import { backend } from '../bridge/backend';
import type { MetersEvent } from '../bridge/types';

let current: MetersEvent = { in: [0, 0], out: [0, 0] };
const listeners = new Set<() => void>();

backend.on('meters', (payload) => {
  current = payload as MetersEvent;
  listeners.forEach((fn) => fn());
});

function subscribe(fn: () => void) {
  listeners.add(fn);
  return () => listeners.delete(fn);
}

export function useMeters(): MetersEvent {
  return useSyncExternalStore(subscribe, () => current);
}
