// Song tone match: whether its window is open, and how the match is going.
import { useSyncExternalStore } from 'react';
import { backend } from '../bridge/backend';
import type { ToneMatchEvent } from '../bridge/types';

interface Store {
  open: boolean;
  playedSeconds: number; // how much of the player's own part there is to use
  match: ToneMatchEvent | null; // null: nothing started
}

let store: Store = { open: false, playedSeconds: 0, match: null };
const listeners = new Set<() => void>();

function update(change: Partial<Store>) {
  store = { ...store, ...change };
  listeners.forEach((fn) => fn());
}

backend.on('toneMatch', (payload) => update({ open: true, match: payload as ToneMatchEvent }));

export async function openToneMatch() {
  const r = await backend.invoke('toneMatchOpen');
  update({ open: true, match: null, playedSeconds: typeof r.playedSeconds === 'number' ? r.playedSeconds : 0 });
}

export function closeToneMatch() {
  if (store.match?.state === 'working') void backend.invoke('toneMatchCancel');
  update({ open: false, match: null });
}

export async function startToneMatch(samePart: boolean) {
  const r = await backend.invoke('toneMatchStart', { samePart });
  if (!r.ok) update({ match: { state: 'failed', file: '', error: r.error ?? 'The match could not start' } });
}

export const againToneMatch = () => update({ match: null });

export function useToneMatch(): Store {
  return useSyncExternalStore(
    (fn) => {
      listeners.add(fn);
      return () => listeners.delete(fn);
    },
    () => store,
  );
}
