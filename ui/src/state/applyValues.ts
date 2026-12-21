// What a "values" event does to the rig the window holds. In its own file
// so it can be tested without a window.
import type { NodeInfo, RigSnapshot, Session, ValuesEvent } from '../bridge/types';

export function applyValues(rig: RigSnapshot, values: ValuesEvent): RigSnapshot {
  let nodes = rig.nodes;
  if (values.nodes) {
    nodes = { ...nodes };
    for (const [id, change] of Object.entries(values.nodes)) {
      const node = nodes[id];
      if (!node) continue;
      const next: NodeInfo = { ...node };
      if (change.bypass !== undefined) next.bypass = change.bypass;
      if (change.params) next.params = node.params.map((p) => (p.id in change.params! ? { ...p, value: change.params![p.id]! } : p));
      if (change.status) next.status = { ...node.status, ...change.status };
      nodes[id] = next;
    }
  }
  let globals = rig.globals;
  if (values.globals) globals = globals.map((g) => (g.id in values.globals! ? { ...g, value: values.globals![g.id]! } : g));
  const session = values.session ? (mergeDeep(rig.session, values.session) as Session) : rig.session;
  return { ...rig, nodes, globals, session, latency: values.latency ?? rig.latency, tempo: values.tempo ?? rig.tempo };
}

// The C++ side sends only what changed, nested; arrays come whole.
export function mergeDeep(base: unknown, change: unknown): unknown {
  if (!isPlainObject(base) || !isPlainObject(change)) return change;
  const out: Record<string, unknown> = { ...base };
  for (const [k, v] of Object.entries(change)) out[k] = mergeDeep(base[k], v);
  return out;
}

const isPlainObject = (v: unknown): v is Record<string, unknown> => typeof v === 'object' && v !== null && !Array.isArray(v);
