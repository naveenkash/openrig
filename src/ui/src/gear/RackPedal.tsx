// A rack effect on the pedalboard. It is no pedal, so it goes in a plain
// box with a window onto it and two footswitches: one switches it on and
// off, the other opens the real panel.
import { Footswitch, Led } from '../components/Controls';
import { GearArt } from '../components/GearArt';
import { useRig } from '../state/rig';
import { UnitName } from './faceParts';
import { PedalLeads } from './Pedal';
import { GearPicture } from './GearPicture';
import type { ModuleProps } from './RackModule';

export function RackPedal({ node, selected, onSelect, onMenu, onEdit, editing }: ModuleProps & { onEdit: () => void; editing: boolean }) {
  const rig = useRig();
  return (
    <div className={`pedal rack-pedal${selected ? ' is-selected' : ''}${node.bypass ? ' is-bypassed' : ''}`} onPointerDown={onSelect}>
      <PedalLeads />
      <GearArt name="box" shape="pedal" />
      <div className="pedal__face">
        <button type="button" className="rack-pedal__window" title={`Open ${node.name} to change its controls`} onClick={onEdit}>
          <GearPicture node={node} width={150} height={176} />
        </button>
        <UnitName node={node} onMenu={onMenu} className="rack-pedal__name" />
        <div className="rack-pedal__feet">
          {/* Edit's lamp is lit while the panel is open. */}
          <div className="rack-pedal__foot">
            <Led on={!node.bypass} color="red" size={10} />
            <Footswitch on={!node.bypass} onToggle={() => rig.setBypass(node.id, !node.bypass)} label={`${node.name} on/off`} />
            <span>Power</span>
          </div>
          <div className="rack-pedal__foot">
            <Led on={editing} color="green" size={10} />
            <Footswitch on={editing} onToggle={onEdit} label={`Edit ${node.name}`} title="Open its panel" />
            <span>Edit</span>
          </div>
        </div>
      </div>
    </div>
  );
}
