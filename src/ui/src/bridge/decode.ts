// The engine sends JSON as base64 (toPage in plugin/PluginEditor.cpp says why).
export function parse(payload: unknown): unknown {
  if (typeof payload !== 'string') return payload;
  const bytes = Uint8Array.from(atob(payload), (c) => c.charCodeAt(0));
  return JSON.parse(new TextDecoder().decode(bytes));
}
