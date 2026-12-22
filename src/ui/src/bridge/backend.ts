// Talks to the C++ editor through JUCE's WebView integration. JUCE injects
// window.__JUCE__.backend; calling a native function means emitting
// "__juce__invoke" and waiting for the matching "__juce__complete".
// Outside the plugin (`npm run dev` in a plain browser, and the tests) a mock backend stands in.
import type { CommandResult } from './types';

interface JuceBackend {
  emitEvent(eventId: string, payload: unknown): void;
  addEventListener(eventId: string, fn: (payload: unknown) => void): unknown;
  removeEventListener(handle: unknown): void;
}

declare global {
  interface Window {
    __JUCE__?: {
      backend?: JuceBackend;
      postMessage?: (message: string) => void;
      initialisationData?: Record<string, unknown[]>;
    };
  }
}

export interface Backend {
  readonly isNative: boolean;
  invoke(command: string, args?: Record<string, unknown>): Promise<CommandResult>;
  on(event: string, fn: (payload: unknown) => void): () => void;
}

function parse(payload: unknown): unknown {
  if (typeof payload !== 'string') return payload;
  try {
    return JSON.parse(payload);
  } catch {
    return payload;
  }
}

function createNativeBackend(juce: JuceBackend): Backend {
  let nextId = 0;
  const pending = new Map<number, (value: CommandResult) => void>();

  juce.addEventListener('__juce__complete', (payload) => {
    const { promiseId, result } = payload as { promiseId: number; result: unknown };
    const resolve = pending.get(promiseId);
    if (!resolve) return;
    pending.delete(promiseId);
    resolve((parse(result) as CommandResult) ?? { ok: false, error: 'No result' });
  });

  return {
    isNative: true,
    invoke(command, args = {}) {
      const resultId = nextId++;
      return new Promise<CommandResult>((resolve) => {
        pending.set(resultId, resolve);
        juce.emitEvent('__juce__invoke', {
          name: 'invoke',
          params: [command, JSON.stringify(args)],
          resultId,
        });
      });
    },
    on(event, fn) {
      const handle = juce.addEventListener(event, (payload) => fn(parse(payload)));
      return () => juce.removeEventListener(handle);
    },
  };
}

function hasNativeBackend(): boolean {
  const juce = window.__JUCE__;
  return !!juce?.backend && Array.isArray(juce.initialisationData?.__juce__functions);
}

// The mock engine, the gear catalog and the factory presets it carries are for
// the browser preview and the tests. They are left out of the built UI: the
// plugin always has the native backend.
const absent: Backend = {
  isNative: false,
  invoke: () => Promise.resolve({ ok: false, error: 'OpenRig is not attached to this window' }),
  on: () => () => {},
};

export const backend: Backend = hasNativeBackend()
  ? createNativeBackend(window.__JUCE__!.backend!)
  : import.meta.env.DEV
    ? (await import('./mock')).createMockBackend()
    : absent;
