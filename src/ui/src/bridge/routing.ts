// Chain types for the browser mock: a port of Rig::zonesFor (src/engine/Rig.cpp)
// and convertChainType (src/presets/RigState.cpp). Keep them in step.
import type { ChainType, ParamInfo, ZoneInfo } from './types';

export type ZoneSpec = Omit<ZoneInfo, 'nodes'>;

export const branchesOf = (t: ChainType) => (t === 'single' ? 1 : t === 'split3' ? 3 : 2);

export function zonesFor(t: ChainType): ZoneSpec[] {
  const z: ZoneSpec[] = [];
  const parallel = t === 'parallel';
  const pre = (id: string, label: string, capacity: number, lane = 0): ZoneSpec => ({
    id,
    label,
    role: 'stomps',
    capacity,
    branch: -1,
    stage: 'pre',
    lane,
  });
  if (t === 'single') z.push(pre('pre', 'Stomps', 12));
  else if (parallel) z.push(pre('inL', 'Stomps L', 6, 0), pre('inR', 'Stomps R', 6, 1));
  else z.push(pre('pre', 'Stomps', 6));
  if (t === 'single' || t === 'split2') z.push({ id: 'di', label: 'DI', role: 'inserts', capacity: 2, branch: -1, stage: 'di', lane: 0 });
  if (t !== 'single') z.push({ id: 'split', label: t === 'split3' ? 'WDW FX' : 'Stereo FX', role: 'stomps', capacity: 3, branch: -1, stage: 'split', lane: 0 });
  for (let b = 0; b < branchesOf(t); b++) {
    const key = `b${b}`;
    const name = t === 'single' ? '' : parallel ? (b === 0 ? ' L' : ' R') : ` ${'ABC'[b]}`;
    const zone = (part: string, label: string, role: ZoneSpec['role'], capacity: number): ZoneSpec => ({
      id: `${key}.${part}`,
      label: label + name,
      role,
      capacity,
      branch: b,
      stage: 'branch',
      lane: b,
    });
    if (t !== 'single') z.push(zone('pre', 'Stomps', 'stomps', 6));
    z.push(zone('amp', 'Amp', 'amp', 1), zone('loop', 'FX Loop', 'inserts', 4), zone('cab', 'Cab', 'cab', t === 'single' ? 2 : 1));
    z.push(zone('post', 'Rack', 'inserts', t === 'single' ? 4 : 2));
  }
  z.push({ id: 'master', label: 'Master', role: 'inserts', capacity: 6, branch: -1, stage: 'master', lane: 0 });
  return z;
}

// The mixer's controls (src/engine/Mixer.cpp).
export const MIXER_ID = 1000000;
export function mixerParams(): ParamInfo[] {
  const out: ParamInfo[] = [];
  for (const [key, name] of [
    ['a', 'Amp A'],
    ['b', 'Amp B'],
    ['c', 'Amp C'],
    ['di', 'DI'],
  ] as const) {
    const di = key === 'di';
    out.push(
      { id: `${key}.level`, name: `${name} Level`, min: -60, max: 12, default: 0, value: 0, unit: 'dB', kind: 'continuous', skew: -12 },
      { id: `${key}.pan`, name: `${name} Pan`, min: -100, max: 100, default: 0, value: 0, unit: '%', kind: 'continuous', skew: 0 },
      { id: `${key}.mute`, name: `${name} Mute`, min: 0, max: 1, default: di ? 1 : 0, value: di ? 1 : 0, unit: '', kind: 'toggle', skew: 0 },
      { id: `${key}.solo`, name: `${name} Solo`, min: 0, max: 1, default: 0, value: 0, unit: '', kind: 'toggle', skew: 0 },
      { id: `${key}.invert`, name: `${name} Invert`, min: 0, max: 1, default: 0, value: 0, unit: '', kind: 'toggle', skew: 0 },
    );
  }
  out.push(
    { id: 'di.delay', name: 'DI Delay', min: 0, max: 20, default: 0, value: 0, unit: 'ms', kind: 'continuous', skew: 0 },
    {
      id: 'di.tap',
      name: 'DI Tap',
      min: 0,
      max: 1,
      default: 0,
      value: 0,
      unit: '',
      kind: 'choice',
      skew: 0,
      choices: ['Before effects', 'After effects'],
    },
  );
  return out;
}

export interface BlockDoc {
  type: string;
  id?: number;
  bypass?: boolean;
  params?: Record<string, number>;
}
export interface RigDoc {
  chainType: string;
  zones: Record<string, BlockDoc[]>;
  mixer?: { params?: Record<string, number> };
}

// The same rig in another chain type: the main path stays, new branches are
// copies of it (without ids, so they become new blocks), and stomps that
// don't fit the new shared zone move to the start of each branch.
export function convertChainType(from: RigDoc, to: ChainType): RigDoc {
  const source = (from.chainType as ChainType) ?? 'single';
  const list = (id: string) => [...(from.zones[id] ?? [])];
  const fresh = (blocks: BlockDoc[]) => blocks.map(({ id: _id, ...rest }) => structuredClone(rest));
  const parts = ['pre', 'amp', 'loop', 'cab', 'post'];
  const branch = (b: number) => Object.fromEntries(parts.map((p) => [p, list(`b${b}.${p}`)])) as Record<string, BlockDoc[]>;
  const specs = zonesFor(to);
  const capacity = (id: string) => specs.find((s) => s.id === id)?.capacity ?? 0;
  const zones: Record<string, BlockDoc[]> = {};
  const put = (id: string, blocks: BlockDoc[], overflow?: BlockDoc[]) => {
    const cap = capacity(id);
    const kept = blocks.slice(0, cap);
    overflow?.push(...blocks.slice(cap));
    if (kept.length) zones[id] = kept;
  };

  const shared = source === 'parallel' ? list('inL') : list('pre');
  const fx = list('split');
  const main = branch(0);
  if (to === 'single') put('pre', [...shared, ...fx, ...main.pre!]);
  else {
    const spill: BlockDoc[] = [];
    put(to === 'parallel' ? 'inL' : 'pre', shared, spill);
    if (to === 'parallel') put('inR', source === 'parallel' ? list('inR') : fresh(zones.inL ?? []));
    put('split', fx);
    main.pre = [...spill, ...main.pre!];
  }
  const rackSpill: BlockDoc[] = [];
  const sourceBranches = branchesOf(source);
  for (let b = 0; b < branchesOf(to); b++) {
    const z = b === 0 ? main : b < sourceBranches ? branch(b) : Object.fromEntries(parts.map((p) => [p, fresh(main[p]!)]));
    for (const p of parts) if (capacity(`b${b}.${p}`) > 0) put(`b${b}.${p}`, z[p]!, b === 0 && p === 'post' ? rackSpill : undefined);
  }
  put('di', list('di'));
  put('master', [...list('master'), ...rackSpill]);

  const params = { ...(from.mixer?.params ?? {}) };
  if (to === 'parallel' && source !== 'parallel') Object.assign(params, { 'a.pan': -100, 'b.pan': 100 });
  else if (to !== 'parallel' && source === 'parallel') Object.assign(params, { 'a.pan': 0, 'b.pan': 0 });
  return { chainType: to, zones, mixer: { params } };
}
