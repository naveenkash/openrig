import type { GearInfo, NodeInfo, ZoneInfo } from '../bridge/types';
import { zoneAccepts } from '../bridge/slots';
import { useRig } from '../state/rig';

function sameFamily(g: GearInfo, node: NodeInfo) {
  // Amps swap with amps, stomps with stomps, racks with racks.
  if (node.category === 'capture' || node.category === 'amp') return g.category === 'amp' || g.category === 'capture';
  return g.category === node.category;
}

// The models a unit's slot can change to, a step to the one before or after it, and what it is based on.
export function useModels(node: NodeInfo | undefined, zone: ZoneInfo | undefined) {
  const rig = useRig();
  const options = node && zone ? rig.gear.filter((g) => zoneAccepts(zone, g.category) && sameFamily(g, node)) : [];
  const index = options.findIndex((g) => g.type === node?.type);
  return {
    options,
    basedOn: rig.gear.find((g) => g.type === node?.type)?.basedOn,
    step(d: number) {
      if (!node || options.length < 2 || index < 0) return;
      void rig.replaceGear(node.id, options[(index + d + options.length) % options.length]!.type);
    },
  };
}
