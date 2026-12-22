// What the Gear View shows when no unit is selected: a section with nothing in it, or an end of the chain.
import type { ZoneInfo } from '../bridge/types';
import { Knob } from '../components/Knob';
import { zoneAccepts } from '../bridge/slots';
import { currentDrag, markDropped, useDrag } from '../state/dnd';
import { useRig } from '../state/rig';
import { Meter } from './BottomBar';
import { GearTile } from './GearTile';

export function EmptyZone({ zone }: { zone: ZoneInfo }) {
  const rig = useRig();
  const drag = useDrag();
  const options = rig.gear.filter((g) => zoneAccepts(zone, g.category));
  const full = zone.nodes.length >= zone.capacity;
  const canTake = !!drag && drag.kind === 'gear' && zoneAccepts(zone, drag.category) && !full;
  return (
    <div
      className={`w-760 px-26 pt-24 pb-18 [border:1px_dashed_rgba(255,255,255,0.22)] rounded-[12px] text-center bg-[rgba(12,12,14,0.78)] [backdrop-filter:blur(6px)] [box-shadow:0_24px_40px_rgba(0,0,0,0.55)] [transition:border-color_0.15s,background-color_0.15s] [&.is-target]:border-white [&.is-target]:[box-shadow:0_0_26px_rgba(255,255,255,0.35)] ${canTake ? 'is-target' : ''}`}
      onDragOver={(e) => {
        if (canTake) e.preventDefault();
      }}
      onDrop={(e) => {
        e.preventDefault();
        const item = currentDrag();
        if (item?.kind === 'gear' && canTake) {
          markDropped();
          void rig.addGear(zone.id, item.type);
        }
      }}
    >
      <div className="font-display text-[24px] font-bold tracking-[0.04em]">{full ? `${zone.label} is full` : `Add to ${zone.label}`}</div>
      <div className="text-muted mx-0 mt-6 mb-18 text-pretty">
        Drag gear here from the browser on the right, or pick one. {zone.capacity > 1 && `Holds up to ${zone.capacity}.`}
      </div>
      {!full && (
        <div className="grid grid-cols-[repeat(auto-fill,minmax(112px,1fr))] gap-4 max-h-300 overflow-y-auto">
          {options.map((g) => (
            <GearTile key={g.type} gear={g} onPick={() => void rig.addGear(zone.id, g.type)} />
          ))}
        </div>
      )}
    </div>
  );
}

export function IoPanel({ which }: { which: 'input' | 'output' }) {
  const rig = useRig();
  const id = which === 'input' ? 'global.inputTrim' : 'global.outputLevel';
  const g = rig.rig?.globals.find((x) => x.id === id);
  if (!g) return null;
  return (
    <div className="flex gap-30 items-center py-30 px-40 rounded-[12px] relative bg-[#1c1d21] [background-image:linear-gradient(#2a2c31,#17181b),var(--tex-brushed)] [background-size:auto,512px_128px] [background-blend-mode:soft-light] [box-shadow:0_30px_45px_rgba(0,0,0,0.7),inset_0_1px_0_rgba(255,255,255,0.14),0_0_0_1px_#000]">
      <Knob
        param={{ ...g, kind: 'continuous', skew: 0 }}
        onChange={(v) => rig.setGlobal(g.id, v)}
        onGesture={(b) => rig.gesture(g.id, b)}
        look="flat"
        size={110}
      />
      <Meter which={which === 'input' ? 'in' : 'out'} vertical />
      <div className="text-muted max-w-220 leading-[1.5] text-pretty">
        {which === 'input' ? 'Input trim sets the level going into the rig.' : 'Output level sets the master volume.'}
        {which === 'output' && rig.rig && rig.rig.latency > 0 && <div>Latency: {rig.rig.latency} samples</div>}
      </div>
    </div>
  );
}
