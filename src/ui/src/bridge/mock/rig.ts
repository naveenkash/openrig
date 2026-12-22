// The rig: its blocks, zones, mixer and tempo, and saving and restoring it.
import { zoneAccepts } from '../slots';
import { MIXER_ID, mixerParams, zonesFor, type RigDoc } from '../routing';
import catalog from '../generated/catalog.json';
import type { ChainType, GearInfo, NodeInfo, ParamInfo, RigSnapshot } from '../types';
import { emit } from './host';
import { type Step, abActive, abSlots, sessionJson, setAb } from './session';

type CatalogEntry = GearInfo & { params: Omit<ParamInfo, 'value'>[] };
export const gear = catalog as unknown as CatalogEntry[];

let nextId = 1;
let revision = 1;
export const nodes = new Map<number, NodeInfo>();
export let chainType: ChainType = 'single';
export let zoneSpecs = zonesFor(chainType);
export const zones = new Map<string, number[]>(zoneSpecs.map((z) => [z.id, []]));
// The mixer: a node outside the zones, as in Rig.
export const mixer: NodeInfo = {
  id: MIXER_ID,
  type: 'sys.mixer',
  name: 'Mixer',
  category: 'utility',
  group: 'System',
  bypass: false,
  params: mixerParams(),
  status: {},
};
nodes.set(MIXER_ID, mixer);
export const globals = [
  { id: 'global.inputTrim', name: 'Input Trim', min: -24, max: 24, default: 0, value: 0, unit: 'dB' },
  { id: 'global.outputLevel', name: 'Output Level', min: -60, max: 12, default: 0, value: 0, unit: 'dB' },
  { id: 'global.tuner', name: 'Tuner', min: 0, max: 1, default: 0, value: 0, unit: '' },
  { id: 'global.tunerMute', name: 'Tuner Mute', min: 0, max: 1, default: 1, value: 1, unit: '' },
];
export let tempo = 120;
export function changeTempo(bpm: number) {
  tempo = Math.min(300, Math.max(40, bpm));
  emit('values', { tempo });
}
export const makeNode = (type: string): NodeInfo | null => {
  const g = gear.find((x) => x.type === type);
  if (!g) return null;
  const node: NodeInfo = {
    id: nextId++,
    type: g.type,
    name: g.name,
    category: g.category,
    group: g.group,
    bypass: false,
    params: g.params.map((p) => ({ ...p, value: p.default })),
    status: { ...g.traits },
  };
  nodes.set(node.id, node);
  return node;
};

export const snapshot = (): RigSnapshot => ({
  revision,
  chainType,
  zones: zoneSpecs.map((z) => ({ ...z, nodes: [...(zones.get(z.id) ?? [])] })),
  mixer: { id: MIXER_ID, type: mixer.type },
  nodes: Object.fromEntries([...nodes.values()].map((n) => [String(n.id), structuredClone(n)])),
  globals: structuredClone(globals),
  latency: 0,
  tempo,
  sampleRate: 48000,
  isStandalone: true,
  version: 'preview',
  session: sessionJson(),
});

export const changed = () => {
  revision++;
  emit('rig', snapshot());
};

export const locate = (id: number): [string, number] => {
  for (const [zone, list] of zones) {
    const i = list.indexOf(id);
    if (i >= 0) return [zone, i];
  }
  return ['', -1];
};

export const zoneOk = (zone: string, type: string) => {
  const spec = zoneSpecs.find((z) => z.id === zone);
  const g = gear.find((x) => x.type === type);
  return !!spec && !!g && zoneAccepts(spec, g.category);
};

// A default rig like the plugin's: a crunch amp into a 4x12, plus a few stomps.
for (const [zone, type] of [
  ['b0.amp', 'amp.amberline'],
  ['b0.cab', 'cab.vintage412'],
] as const) {
  const n = makeNode(type);
  if (n) zones.get(zone)!.push(n.id);
}
for (const g of gear.filter((x) => x.category === 'stomp').slice(0, 4)) {
  const n = makeNode(g.type);
  if (n) zones.get('pre')!.push(n.id);
}

export const rigDoc = (): RigDoc => ({
  chainType,
  mixer: { params: Object.fromEntries(mixer.params.map((p) => [p.id, p.value])) },
  zones: Object.fromEntries(
    [...zones]
      .filter(([, list]) => list.length > 0)
      .map(([zone, list]) => [
        zone,
        list.map((id) => {
          const n = nodes.get(id)!;
          return { type: n.type, id: n.id, bypass: n.bypass, params: Object.fromEntries(n.params.map((p) => [p.id, p.value])) };
        }),
      ]),
  ),
});

const applyMixer = (doc: RigDoc) => {
  for (const p of mixer.params) p.value = doc.mixer?.params?.[p.id] ?? p.default;
};

const sameStructure = (doc: RigDoc) =>
  (doc.chainType ?? 'single') === chainType &&
  zoneSpecs.every((z) => {
    const live = zones.get(z.id) ?? [];
    const saved = doc.zones[z.id] ?? [];
    return live.length === saved.length && saved.every((b, i) => b.id === live[i] && nodes.get(live[i]!)?.type === b.type);
  });

export const restore = (doc: RigDoc) => {
  if (sameStructure(doc)) {
    const changes: Record<string, { bypass?: boolean; params?: Record<string, number> }> = {};
    for (const list of Object.values(doc.zones))
      for (const b of list) {
        const n = nodes.get(b.id!)!;
        n.bypass = b.bypass ?? false;
        for (const p of n.params) if (b.params && p.id in b.params) p.value = b.params[p.id]!;
        changes[String(n.id)] = { bypass: n.bypass, params: Object.fromEntries(n.params.map((p) => [p.id, p.value])) };
      }
    applyMixer(doc);
    changes[String(MIXER_ID)] = { params: Object.fromEntries(mixer.params.map((p) => [p.id, p.value])) };
    emit('values', { nodes: changes });
    return;
  }
  nodes.clear();
  nodes.set(MIXER_ID, mixer);
  applyMixer(doc);
  chainType = (doc.chainType as ChainType) ?? 'single';
  zoneSpecs = zonesFor(chainType);
  zones.clear();
  for (const z of zoneSpecs) zones.set(z.id, []);
  const used = new Set<number>();
  for (const [zone, list] of Object.entries(doc.zones)) {
    if (!zones.has(zone)) continue;
    for (const b of list) {
      const n = makeNode(b.type);
      if (!n) continue;
      if (b.id && b.id !== MIXER_ID && !used.has(b.id)) {
        nodes.delete(n.id);
        n.id = b.id;
        nodes.set(n.id, n);
      }
      used.add(n.id);
      n.bypass = b.bypass ?? false;
      for (const p of n.params) if (b.params && p.id in b.params) p.value = b.params[p.id]!;
      zones.get(zone)!.push(n.id);
    }
  }
  nextId = Math.max(nextId, ...[...nodes.keys()].filter((id) => id !== MIXER_ID).map((id) => id + 1));
  changed();
};

export const capture = (): Omit<Step, 'label'> => ({ rig: rigDoc(), ab: abActive, slots: structuredClone(abSlots) });
export const apply = (step: Omit<Step, 'label'>) => {
  restore(step.rig);
  setAb(step.ab, step.slots);
};
