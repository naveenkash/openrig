// Commands for one model's settings: copy, paste and its presets.
import type { NodeInfo } from '../types';
import { commands, emit } from './host';
import { nodes } from './rig';

// One model's settings: copy/paste and presets (kept in memory here).
let nodeClip: { type: string; params: Record<string, number> } | null = null;
const modelPresets = new Map<string, Map<string, Record<string, number>>>();
const paramsOf = (n: NodeInfo) => Object.fromEntries(n.params.map((p) => [p.id, p.value]));
const applyParams = (n: NodeInfo, values: Record<string, number>) => {
  for (const p of n.params) if (p.id in values) p.value = values[p.id]!;
  emit('values', { nodes: { [String(n.id)]: { params: paramsOf(n) } } });
};
const presetNames = (type: string) => [...(modelPresets.get(type)?.keys() ?? [])].sort();
commands.copyNode = (a) => {
  const n = nodes.get(Number(a.node));
  if (!n) return { ok: false, error: 'No such block' };
  nodeClip = { type: n.type, params: paramsOf(n) };
  return { ok: true, type: n.type };
};
commands.pasteNode = (a) => {
  const n = nodes.get(Number(a.node));
  if (!n || !nodeClip || nodeClip.type !== n.type) return { ok: false, error: 'Settings can only be pasted onto the same model' };
  applyParams(n, nodeClip.params);
  return { ok: true };
};
commands.modelPresets = (a) => ({ ok: true, presets: presetNames(String(a.type)) });
commands.modelPresetSave = (a) => {
  const n = nodes.get(Number(a.node));
  const name = String(a.name ?? '').trim();
  if (!n) return { ok: false, error: 'No such block' };
  if (!name) return { ok: false, error: 'Give the preset a name' };
  if (!modelPresets.has(n.type)) modelPresets.set(n.type, new Map());
  modelPresets.get(n.type)!.set(name, paramsOf(n));
  return { ok: true, presets: presetNames(n.type) };
};
commands.modelPresetLoad = (a) => {
  const n = nodes.get(Number(a.node));
  const values = n && modelPresets.get(n.type)?.get(String(a.name));
  if (!n || !values) return { ok: false, error: "That preset can't be read" };
  applyParams(n, values);
  return { ok: true };
};
commands.modelPresetDelete = (a) => {
  modelPresets.get(String(a.type))?.delete(String(a.name));
  return { ok: true, presets: presetNames(String(a.type)) };
};
