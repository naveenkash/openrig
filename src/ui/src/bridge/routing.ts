// Chain types for the browser mock: the zones and the mixer's controls as the
// engine wrote them, and a port of convertChainType (src/presets/RigState.cpp),
// which routing.test.ts holds to the engine's own results.
import rules from './generated/rig.json';
import type { ChainType, ParamInfo, ZoneInfo } from './types';

export type ZoneSpec = Omit<ZoneInfo, 'nodes'>;

type Rules = { branches: number; zones: ZoneSpec[] };
const chainTypes = rules.chainTypes as Record<ChainType, Rules>;

export const branchesOf = (t: ChainType) => chainTypes[t].branches;
export const zonesFor = (t: ChainType): ZoneSpec[] => chainTypes[t].zones;

export const MIXER_ID = rules.mixer.id;
export const mixerParams = () => (rules.mixer.params as Omit<ParamInfo, 'value'>[]).map((p): ParamInfo => ({ ...p, value: p.default }));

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

  const params = { ...from.mixer?.params };
  if (to === 'parallel' && source !== 'parallel') Object.assign(params, { 'a.pan': -100, 'b.pan': 100 });
  else if (to !== 'parallel' && source === 'parallel') Object.assign(params, { 'a.pan': 0, 'b.pan': 0 });
  return { chainType: to, zones, mixer: { params } };
}
