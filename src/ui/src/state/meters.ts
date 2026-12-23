// Meter levels arrive 30 times a second. They live outside React state so
// only what shows them is drawn again.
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

// For the moment something is pressed.
export const metersNow = () => current;

// One part of them: a component is drawn again only when its part changes, so take a value, not the object around it.
export function useMeter<T>(part: (meters: MetersEvent) => T): T {
  return useSyncExternalStore(subscribe, () => part(current));
}
