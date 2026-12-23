// The module rack: what an FX loop, rack, DI or master slot looks like in
// the Gear View. A powered frame of equal bays. A rack effect fills one with
// its own panel (RackModule); a pedal or a capture, which was not made for a
// rack, rides in a carrier that shows a picture of it and opens it. A bay
// with nothing in it is open; the frame past the last bay is blanked off.
import type { NodeInfo, ZoneInfo } from '../bridge/types';
import { Led, Rocker } from '../components/Controls';
import { artUrl } from '../components/art';
import { GearArt } from '../components/GearArt';
import { useRig } from '../state/rig';
import { UnitName } from './faceParts';
import { GearPicture } from './GearPicture';
import type { ModuleProps } from './RackModule';

// A pedal or a capture in a rack bay. The window shows the unit itself, with its
// controls where they are set; Edit opens it at full size; Power is its
// on/off switch.
export function CarrierModule({ node, selected, onSelect, onMenu, onEdit }: ModuleProps & { onEdit: () => void }) {
  const rig = useRig();
  return (
    <div className={`module module--carrier${selected ? ' is-selected' : ''}${node.bypass ? ' is-bypassed' : ''}`} onPointerDown={onSelect}>
      <GearArt name="plate" shape="rack" />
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

// An empty bay: the dark inside of the frame, with the connector a unit
// plugs into. Gear dragged from the browser or the chain lands in it; a
// click opens the list of what fits.
export function OpenBay({ slot, onPick, armed }: { slot: number; onPick: (e: { x: number; y: number }) => void; armed: boolean }) {
  return (
    <button
      type="button"
      className={`open-bay${armed ? ' is-armed' : ''}`}
      aria-label={`Slot ${slot}, empty. Choose what goes in it`}
      title="Empty slot: drag gear here, or click to choose"
      onClick={(e) => {
        const r = e.currentTarget.getBoundingClientRect();
        // From the keyboard there is no pointer position: open it in the middle.
        onPick(e.detail ? { x: e.clientX, y: e.clientY } : { x: r.left + r.width / 2, y: r.top + r.height / 3 });
      }}
    >
      <img className="bay-board" src={artUrl('bay')} alt="" draggable={false} decoding="sync" />
    </button>
  );
}

// The frame past its last bay, closed off with perforated steel. Nothing goes here.
export function BlankPanel() {
  return (
    <div className="module module--blank">
      <GearArt name="plate" shape="rack" />
      <span className="module__vent" />
      <span className="module__band" />
      <span className="module__vent" />
    </div>
  );
}

// The frame's left end: which section of the rig this is, and one switch
// for everything in it.
export function RackEnd({ zone, units }: { zone: ZoneInfo; units: NodeInfo[] }) {
  const rig = useRig();
  const anyOn = units.some((n) => !n.bypass);
  return (
    <div className="lunchbox__end">
      {/* The section's name, punched into a strip of label tape. */}
      <div className="lunchbox__tag">
        <span>{zone.label}</span>
      </div>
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
