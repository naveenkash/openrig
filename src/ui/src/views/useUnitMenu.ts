// The right-click menu of a unit, the same wherever the unit is drawn.
import type { NodeInfo } from '../bridge/types';
import type { MenuItem } from '../components/ContextMenu';
import { midiMenuItems } from '../components/MidiLearn';
import { modelMenuItems, useModelClipboard } from '../components/ModelMenu';
import { useMidi } from '../state/midi';
import { useRig } from '../state/rig';

export function useUnitMenu(): (unit: NodeInfo) => MenuItem[] {
  const rig = useRig();
  const midiState = useMidi();
  const clipboardType = useModelClipboard();
  // The units beside it in a rack or on the pedalboard, switched all at once.
  const all = (unit: NodeInfo): MenuItem[] => {
    const zone = rig.rig?.zones.find((z) => z.nodes.includes(unit.id));
    if (!zone || zone.nodes.length < 2) return [];
    const anyOn = zone.nodes.some((id) => rig.node(id)?.bypass === false);
    return [{ label: anyOn ? 'Bypass all' : 'Turn all on', action: () => zone.nodes.forEach((id) => rig.setBypass(id, anyOn)) }];
  };
  return (unit) => [
    { label: unit.bypass ? 'Turn on' : 'Bypass', action: () => rig.setBypass(unit.id, !unit.bypass) },
    ...all(unit),
    { label: 'Reset to defaults', action: () => rig.resetNode(unit.id) },
    ...modelMenuItems(unit, clipboardType),
    ...midiMenuItems({ target: 'bypass', node: unit.id }, midiState).map((item) => ({
      ...item,
      label: item.label.replace('MIDI Learn', 'MIDI Learn On/Off'),
    })),
    { label: 'Remove', action: () => void rig.removeGear(unit.id), danger: true },
  ];
}
