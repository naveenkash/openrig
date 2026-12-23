// A small picture of a piece of gear, for the chain strip and the gear
// browser. It is the gear's own faceplate, shrunk: whatever is drawn at
// full size is what the picture shows, so the two cannot drift apart.
import { memo } from 'react';
import type { GearInfo, NodeInfo } from '../bridge/types';
import { FitInside } from '../components/FitInside';
import { SmallArt } from '../components/GearArt';
import { AmpHead, CaptureAmp } from './AmpHead';
import { CabBox } from './CabBox';
import { Pedal } from './Pedal';
import { lookFor } from './looks';
import { RackModule } from './RackModule';

export function Faceplate({ node }: { node: NodeInfo }) {
  if (node.type === 'nam') return <CaptureAmp node={node} />;
  switch (lookFor(node.type, node.category).shape) {
    case 'amp':
      return <AmpHead node={node} />;
    case 'cab':
      return <CabBox node={node} />;
    case 'rack':
      return <RackModule node={node} />;
    case 'pedal':
      return <Pedal node={node} />;
  }
}

export const GearPicture = memo(function GearPicture({ node, width, height }: { node: NodeInfo; width: number; height: number }) {
  return (
    <FitInside width={width} height={height} className="gear-picture group-[.is-bypassed]/thumb:in-[.thumbBody]:[filter:brightness(0.42)_saturate(0.4)]">
      <SmallArt.Provider value>
        <Faceplate node={node} />
      </SmallArt.Provider>
    </FitInside>
  );
});

// Gear that is not in the rig yet, as it comes out of the box: every
// control at its default. One per model, so its picture is drawn once.
const fresh = new Map<string, NodeInfo>();
export function freshNode(gear: GearInfo): NodeInfo {
  let node = fresh.get(gear.type);
  if (!node) {
    node = {
      id: -1,
      type: gear.type,
      name: gear.name,
      category: gear.category,
      group: gear.group,
      bypass: false,
      params: (gear.params ?? []).map((p) => ({ ...p, value: p.default })),
      status: gear.traits ?? {},
    };
    fresh.set(gear.type, node);
  }
  return node;
}
