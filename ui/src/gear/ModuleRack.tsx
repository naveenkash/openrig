// The module rack: what an FX loop, rack, DI or master slot looks like in
// the Gear View. A powered frame of equal bays: whatever is fitted, pedal,
// rack unit or capture, rides in the same carrier, which shows a picture of
// it and opens it for editing. An empty bay is a vented blank panel.
import type { MouseEvent } from 'react';
import type { NodeInfo, ZoneInfo } from '../bridge/types';
import { Led, Rocker } from '../components/Controls';
import { useRig } from '../state/rig';
import { UnitName } from './Faceplates';
import { GearPicture } from './GearPicture';

interface ModuleProps {
  node: NodeInfo;
  selected?: boolean;
  onSelect?: () => void;
  onMenu?: (e: MouseEvent) => void;
}

function ModuleScrews() {
  return (
    <>
      <span className="module__screw module__screw--tl" />
      <span className="module__screw module__screw--tr" />
      <span className="module__screw module__screw--bl" />
      <span className="module__screw module__screw--br" />
    </>
  );
}

// One unit in a rack bay. The window shows the unit itself, with its
// controls where they are set; Edit opens it at full size; Power is its
// on/off switch.
export function CarrierModule({ node, selected, onSelect, onMenu, onEdit }: ModuleProps & { onEdit: () => void }) {
  const rig = useRig();
  return (
    <div className={`module module--carrier${selected ? ' is-selected' : ''}${node.bypass ? ' is-bypassed' : ''}`} onPointerDown={onSelect}>
      <ModuleScrews />
      <div className="module__head">
        <UnitName node={node} onMenu={onMenu} className="module__title" />
      </div>
      <div
        className="module__window"
        role="button"
        tabIndex={0}
        aria-label={`Open ${node.name} to change its controls`}
        title={`Open ${node.name} to change its controls`}
        onClick={onEdit}
        onKeyDown={(e) => (e.key === 'Enter' || e.key === ' ') && onEdit()}
      >
        <GearPicture node={node} width={132} height={156} />
      </div>
      <div className="module__keys">
        <div className="module__key-cell">
          <button type="button" className="module__key" aria-label={`Edit ${node.name}`} onClick={onEdit} />
          <span>Edit</span>
        </div>
        <div className="module__key-cell">
          <Led on={!node.bypass} color="red" size={9} />
          <button
            type="button"
            className={`module__key module__key--power${node.bypass ? '' : ' is-on'}`}
            aria-pressed={!node.bypass}
            aria-label={`${node.name} on/off`}
            onClick={() => rig.setBypass(node.id, !node.bypass)}
          />
          <span>Power</span>
        </div>
      </div>
    </div>
  );
}

// An empty slot. Gear dragged from the browser lands in it; a click opens
// the list of what fits.
export function BlankPanel({ onPick, armed }: { onPick?: () => void; armed?: boolean }) {
  return (
    <button
      type="button"
      className={`module module--blank${armed ? ' is-armed' : ''}`}
      disabled={!onPick}
      title="Empty slot: drag gear here, or click to pick"
      onClick={onPick}
    >
      <ModuleScrews />
      <span className="module__vent" />
      <span className="module__badge" aria-hidden="true">
        <span className="module__emblem">+</span>
      </span>
      <span className="module__vent" />
    </button>
  );
}

// The frame's left end: which section of the rig this is, and one switch
// for everything in it.
export function RackEnd({ zone, units }: { zone: ZoneInfo; units: NodeInfo[] }) {
  const rig = useRig();
  const anyOn = units.some((n) => !n.bypass);
  return (
    <div className="lunchbox__end">
      <ModuleScrews />
      {/* The section's name, punched into a strip of label tape. */}
      <div className="lunchbox__tag">
        <span>{zone.label}</span>
      </div>
      <span className="lunchbox__louvres" aria-hidden="true" />
      <div className="lunchbox__power">
        <Led on={anyOn} color="red" size={9} />
        <Rocker
          on={anyOn}
          disabled={units.length === 0}
          label={anyOn ? `Bypass everything in ${zone.label}` : `Switch everything in ${zone.label} on`}
          onToggle={() => units.forEach((n) => rig.setBypass(n.id, anyOn))}
        />
      </div>
      <div className="lunchbox__brand">
        <b>OpenRig</b>
        <span>Module Rack</span>
        <span>
          {units.length} of {zone.capacity} slots
        </span>
      </div>
    </div>
  );
}
