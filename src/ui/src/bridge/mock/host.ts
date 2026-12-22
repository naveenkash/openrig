// What every area of the mock engine shares: the command table and the events
// it sends to the interface.
import type { CommandResult } from '../types';

export type Args = Record<string, unknown>;
export type Commands = Record<string, (a: Args) => CommandResult>;

// Each area adds its own commands, as src/app/commands/ does.
export const commands: Commands = {};

const listeners = new Map<string, Set<(payload: unknown) => void>>();

export const emit = (event: string, payload: unknown) => listeners.get(event)?.forEach((fn) => fn(payload));

export function on(event: string, fn: (payload: unknown) => void) {
  if (!listeners.has(event)) listeners.set(event, new Set());
  listeners.get(event)!.add(fn);
  return () => listeners.get(event)?.delete(fn);
}
