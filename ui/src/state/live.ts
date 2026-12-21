// Live Mode (F23): the state the C++ side sends whenever it changes, and
// the commands. The footswitches themselves are handled in C++
// (engine/Live.h); the screen mirrors them and can do the same by mouse
// or with the keys 1-4.
import { useSyncExternalStore } from 'react';
import { backend } from '../bridge/backend';
import type { LiveModeName, LiveState } from '../bridge/types';

let state: LiveState | null = null;
const listeners = new Set<() => void>();
const emit = () => listeners.forEach((fn) => fn());

function accept(next: LiveState | null) {
  state = next;
  emit();
}

backend.on('live', (payload) => accept(payload as LiveState));

export function useLive(): LiveState | null {
  return useSyncExternalStore(
    (fn) => {
      listeners.add(fn);
      return () => listeners.delete(fn);
    },
    () => state,
  );
}

const run = (args: Record<string, unknown>) => backend.invoke('live', args);

export const live = {
  async open(): Promise<string> {
    const r = await backend.invoke('liveView', { open: true });
    if (!r.ok) return r.error ?? 'Live Mode could not start';
    accept(r.live as LiveState);
    return '';
  },
  close() {
    accept(null);
    void backend.invoke('liveView', { open: false });
  },
  slot: (slot: number) => run({ op: 'slot', slot }),
  stomp: (stomp: number) => run({ op: 'stomp', stomp }),
  bank: (step: number) => run({ op: 'bank', step }),
  preset: (step: number) => run({ op: 'preset', step }),
  mode: (mode: LiveModeName) => run({ op: 'mode', mode }),
  tap: () => run({ op: 'tap' }),
  looper: (what: 'track' | 'undo' | 'playStop', track = 0) => run({ op: 'looper', what, track }),
  // The set list is the program change table.
  assign: (program: number, preset: string) => run({ op: 'assign', program, preset }),
  fill: () => run({ op: 'fill' }),
  learn: (what: number) => run({ op: 'learn', what }),
  calibrate: (on: boolean, keep = true) => run({ op: 'calibrate', on, keep }),
};

export { comboHint, switchRoles } from './liveRoles';
