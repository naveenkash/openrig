// What is being dragged right now. HTML5 drag data can't be read during
// dragover in WebKit, so the payload lives here and the dataTransfer only
// carries a marker.
import { useSyncExternalStore } from 'react';
import type { Category } from '../bridge/types';

export type DragItem = { kind: 'gear'; type: string; category: Category } | { kind: 'node'; id: number; category: Category; fromZone: string };

let current: DragItem | null = null;
let dropped = false;
const listeners = new Set<() => void>();
const notify = () => listeners.forEach((fn) => fn());

export function startDrag(e: React.DragEvent, item: DragItem) {
  current = item;
  dropped = false;
  e.dataTransfer.setData('text/plain', item.kind === 'gear' ? item.type : `node:${item.id}`);
  e.dataTransfer.effectAllowed = 'move';
  notify();
}

// Returns whether the item was dropped on a valid target.
export function endDrag(): { item: DragItem | null; dropped: boolean } {
  const result = { item: current, dropped };
  current = null;
  notify();
  return result;
}

export function markDropped() {
  dropped = true;
}

export function currentDrag(): DragItem | null {
  return current;
}

export function useDrag(): DragItem | null {
  return useSyncExternalStore(
    (fn) => {
      listeners.add(fn);
      return () => listeners.delete(fn);
    },
    () => current,
  );
}

// Which gear a zone takes; mirrors accepts() in src/app/UiController.cpp.
// A capture may be a whole amp, so it goes in the amp slot or a rack after it:
// not on a stomp board, and not on the DI path, which is the guitar's own signal.
export function zoneAccepts(zone: { role: string; stage: string }, category: Category): boolean {
  if (zone.role === 'amp') return category === 'amp' || category === 'capture';
  if (zone.role === 'cab') return category === 'cab';
  if (category === 'capture') return zone.role === 'inserts' && zone.stage !== 'di';
  return category !== 'amp' && category !== 'cab';
}
