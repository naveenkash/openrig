// The module rack: what an FX loop, rack, DI or master slot looks like in
// the Gear View. Units stand side by side as vertical modules in a powered
// frame; an empty slot is a vented blank panel; a pedal or capture put in
// one of these slots rides in a carrier module and opens for editing.
import { useLayoutEffect, useRef, useState, type CSSProperties, type MouseEvent } from 'react';
import type { NodeInfo, ParamInfo, ZoneInfo } from '../bridge/types';
import { ChoiceSelector, Led, ParamControl, Rocker, ToggleSwitch } from '../components/Controls';
import { Fader } from '../components/Fader';
import { formatValue } from '../components/paramMath';
import { useRig } from '../state/rig';
import { CaptureAmp, Pedal, styleFor, UnitName } from './Faceplates';
import { lookFor } from './looks';

interface ModuleProps {
  node: NodeInfo;
  selected?: boolean;
  onSelect?: () => void;
  onMenu?: (e: MouseEvent) => void;
}

// Many-position choices are rotary switches, so they sit with the knobs.
const isDial = (p: ParamInfo) => p.kind === 'continuous' || (p.kind === 'choice' && (p.choices?.length ?? 0) > 4);

// How many slot widths a unit's panel takes: a bank of sliders doesn't fit
// one, nor do more rows of knobs and switches than the panel is tall.
function spanOf(node: NodeInfo): number {
  const look = lookFor(node.type, node.category);
  if (look.sliders) return 3;
  const dials = node.params.filter(isDial).length;
  const rest = node.params.filter((p) => !isDial(p));
  // Knobs go two to a row; each selector takes a row to itself, and the toggles share one.
  // A glass face shows each knob's value under it, so its rows are taller.
  const rows =
    (dials <= 2 ? dials * 1.1 : Math.ceil(dials / 2)) * (look.face === 'glass' ? 1.3 : 1) +
    rest.filter((p) => p.kind === 'choice').length * 0.55 +
    (rest.some((p) => p.kind !== 'choice') ? 0.6 : 0);
  return rows > 4.2 ? 2 : 1;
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

export function RackModule({ node, selected, onSelect, onMenu }: ModuleProps) {
  const rig = useRig();
  const look = lookFor(node.type, node.category);
  const set = (p: ParamInfo) => (v: number) => rig.setParam(node.id, p.id, v);
  const readout = look.face === 'glass';
  const span = spanOf(node);
  const dials = node.params.filter((p) => isDial(p) && !(look.sliders && p.id.startsWith('band')));
  const bands = look.sliders ? node.params.filter((p) => p.id.startsWith('band')) : [];
  const switches = node.params.filter((p) => !isDial(p));
  // An odd number of knobs: the first one stands alone at the top, larger.
  const lead = span === 1 && dials.length > 2 && dials.length % 2 === 1;
  return (
    <div
      className={`module rack-unit--${look.face ?? 'black'}${selected ? ' is-selected' : ''}${node.bypass ? ' is-bypassed' : ''}`}
      style={{ ...styleFor(look), '--span': span } as CSSProperties}
      onPointerDown={onSelect}
    >
      <ModuleScrews />
      <div className="module__head">
        <UnitName node={node} onMenu={onMenu} className="module__title" />
      </div>
      <div className="module__body">
        {bands.length > 0 && (
          <div className="rack-sliders">
            {bands.map((p) => (
              <div key={p.id} className="rack-slider">
                <Fader param={p} onChange={set(p)} label={`${p.name} Hz`} height={230} marks={[]} bare />
                <span className="rack-slider__label">{p.name}</span>
              </div>
            ))}
          </div>
        )}
        {dials.length > 0 && (
          <div className={`module__dials${dials.length <= 2 && bands.length === 0 ? ' module__dials--column' : ''}`}>
            {dials.map((p, i) => (
              <div key={p.id} className={`rack-control${lead && i === 0 ? ' module__lead' : ''}`}>
                <ParamControl
                  ticks
                  param={p}
                  onChange={set(p)}
                  look={look.knob}
                  size={(lead && i === 0) || dials.length <= 2 ? 62 : dials.length > 8 && span === 1 ? 44 : dials.length > 6 ? 52 : 56}
                />
                {readout && <span className="rack-control__lcd">{formatValue(p, p.value)}</span>}
              </div>
            ))}
          </div>
        )}
        {switches.length > 0 && (
          <div className="module__switches">
            {/* The toggles share a row; each selector then has one to itself. */}
            {[...switches.filter((p) => p.kind !== 'choice'), ...switches.filter((p) => p.kind === 'choice')].map((p) =>
              p.kind === 'choice' ? <ChoiceSelector key={p.id} param={p} onChange={set(p)} /> : <ToggleSwitch key={p.id} param={p} onChange={set(p)} />,
            )}
          </div>
        )}
      </div>
      <div className="module__foot">
        <span className="module__led" aria-hidden="true" />
        <span>OpenRig · {node.group}</span>
      </div>
    </div>
  );
}

// The unit itself behind the carrier's window: the same drawing as on the
// pedalboard, with its knobs where they are set, scaled to fit. It is only
// a picture here (inert); Edit opens the real one.
function GearInWindow({ node }: { node: NodeInfo }) {
  const ref = useRef<HTMLDivElement>(null);
  const [scale, setScale] = useState(0);
  useLayoutEffect(() => {
    const el = ref.current;
    if (!el) return;
    // Layout size, before the transform: the room is the window less a margin.
    const fit = () => setScale(Math.min(132 / el.offsetWidth, 156 / el.offsetHeight));
    fit();
    const seen = new ResizeObserver(fit);
    seen.observe(el);
    return () => seen.disconnect();
  }, []);
  return (
    <div ref={ref} className="module__gear" inert style={{ transform: `translate(-50%, -50%) scale(${scale})`, visibility: scale ? 'visible' : 'hidden' }}>
      {node.type === 'nam' ? <CaptureAmp node={node} /> : <Pedal node={node} />}
    </div>
  );
}

// A pedal or a capture in a rack slot: it rides in a carrier with a window
// onto it. Edit opens its own controls; Power is its footswitch.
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
        <GearInWindow node={node} />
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

export const moduleShape = (node: NodeInfo): 'module' | 'carrier' =>
  node.type !== 'nam' && lookFor(node.type, node.category).shape === 'rack' ? 'module' : 'carrier';
