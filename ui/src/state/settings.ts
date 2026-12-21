// User preferences kept by the C++ side (settings.json), shared by every
// OpenRig window. Loaded once; writes go straight through.
import { useCallback, useEffect, useState } from 'react';
import { backend } from '../bridge/backend';

type Settings = Record<string, unknown>;
let cache: Settings | null = null;
const listeners = new Set<(s: Settings) => void>();

async function load(): Promise<Settings> {
  if (cache) return cache;
  const r = await backend.invoke('getSettings');
  cache = r.ok && r.settings && typeof r.settings === 'object' ? (r.settings as Settings) : {};
  return cache;
}

export function useSetting<T>(key: string, fallback: T): [T, (value: T) => void] {
  const [value, setValue] = useState<T>(() => (cache && key in cache ? (cache[key] as T) : fallback));
  useEffect(() => {
    let alive = true;
    void load().then((s) => {
      if (alive && key in s) setValue(s[key] as T);
    });
    const listener = (s: Settings) => {
      if (key in s) setValue(s[key] as T);
    };
    listeners.add(listener);
    return () => {
      alive = false;
      listeners.delete(listener);
    };
  }, [key]);
  const update = useCallback(
    (next: T) => {
      cache = { ...(cache ?? {}), [key]: next };
      for (const l of listeners) l(cache);
      void backend.invoke('setSetting', { key, value: next });
    },
    [key],
  );
  return [value, update];
}
