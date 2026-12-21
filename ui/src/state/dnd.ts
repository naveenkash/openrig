// What is being dragged right now. HTML5 drag data can't be read during
// dragover in WebKit, so the payload lives here and the dataTransfer only
// carries a marker.
import { useSyncExternalStore } from 'react';
import type { Category } from '../bridge/types';

export type DragItem =
  | { kind: 'gear'; type: string; category: Category }
  | { kind: 'node'; id: number; category: Category; fromZone: string };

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
export function zoneAccepts(role: string, category: Category): boolean {
  if (role === 'amp') return category === 'amp' || category === 'capture';
  if (role === 'cab') return category === 'cab';
  return category !== 'amp' && category !== 'cab';
}
