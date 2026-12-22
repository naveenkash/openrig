// Stomp boxes.
import type { ParamInfo } from '../bridge/types';
import { ChoiceSelector, Footswitch, Led, ToggleSwitch } from '../components/Controls';
import { Knob } from '../components/Knob';
import { Screws, styleFor, UnitName, type UnitProps, useNodeActions } from './faceParts';
import { lookFor } from './looks';
import { PedalMotif } from './PedalArt';
import { TreadlePedal } from './TreadlePedal';

// A patch lead in each of the top sockets: in on the right, out on the left.
export function PedalLeads() {
  return (['in', 'out'] as const).map((side) => (
    <span key={side} className={`pedal__lead pedal__lead--${side}`} aria-hidden="true">
      <span className="pedal__cable" />
      <span className="pedal__boot" />
      <span className="pedal__plug" />
      <span className="pedal__nut" />
    </span>
  ));
}

function Stompbox({ node, selected, onSelect, onMenu }: UnitProps) {
  const look = lookFor(node.type, node.category);
  const { set, toggleBypass } = useNodeActions(node);
  // Many-position choices are rotary switches, so they sit with the knobs.
  const isDial = (p: ParamInfo) => p.kind === 'continuous' || (p.kind === 'choice' && (p.choices?.length ?? 0) > 4);
  const knobs = node.params.filter(isDial);
  const others = node.params.filter((p) => !isDial(p));
  const wide = knobs.length > 4;
  return (
    <div
      className={`pedal finish-${look.finish ?? 'gloss'} logo-${look.logo ?? 'block'} trim-${look.trim ?? 'none'}${wide ? ' pedal--wide' : ''}${selected ? ' is-selected' : ''}${node.bypass ? ' is-bypassed' : ''}`}
      style={styleFor(look)}
      onPointerDown={onSelect}
    >
      <PedalLeads />
      <div className="pedal__face">
        <Screws />
        <span className="pedal__trim" aria-hidden="true" />
        <PedalMotif type={node.type} />
        <div className="pedal__knobs">
          {knobs.map((p) => (
            <Knob ticks key={p.id} param={p} onChange={set(p)} look={look.knob} size={knobs.length > 3 ? 36 : 44} />
          ))}
        </div>
        {others.length > 0 && (
          <div className="pedal__switches">
            {others.map((p) =>
              p.kind === 'choice' ? <ChoiceSelector key={p.id} param={p} onChange={set(p)} /> : <ToggleSwitch key={p.id} param={p} onChange={set(p)} />,
            )}
          </div>
        )}
        <div className="pedal__label">
          <UnitName node={node} onMenu={onMenu} className="pedal__name" />
          <div className="pedal__brand">OpenRig</div>
        </div>
        <div className="pedal__foot">
          <span className="pedal__lamp">
            <Led on={!node.bypass} color="red" size={10} />
          </span>
          <Footswitch on={!node.bypass} onToggle={toggleBypass} label={`${node.name} on/off`} />
        </div>
      </div>
    </div>
  );
}

export function Pedal(props: UnitProps) {
  return props.node.type === 'wah' || props.node.type === 'volume' ? <TreadlePedal {...props} /> : <Stompbox {...props} />;
}
