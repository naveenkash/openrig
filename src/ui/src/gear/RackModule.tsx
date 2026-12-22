// A rack effect as it stands in a bay: its own upright front panel, one bay
// wide, with every control on it live. It is also what its picture shows
// and what opens from a pedal box, so there is one drawing of each unit.
import type { MouseEvent } from 'react';
import type { NodeInfo, ParamInfo } from '../bridge/types';
import { ChoiceSelector, ParamControl, ToggleSwitch } from '../components/Controls';
import { Fader } from '../components/Fader';
import { formatValue } from '../components/paramMath';
import { useRig } from '../state/rig';
import { styleFor, UnitName } from './Faceplates';
import { lookFor } from './looks';
import { moduleLayout } from './moduleLayout';

export interface ModuleProps {
  node: NodeInfo;
  selected?: boolean;
  onSelect?: () => void;
  onMenu?: (e: MouseEvent) => void;
}

export function ModuleScrews() {
  return (
    <>
      <span className="module__screw module__screw--tl" />
      <span className="module__screw module__screw--tr" />
      <span className="module__screw module__screw--bl" />
      <span className="module__screw module__screw--br" />
    </>
  );
}

export const isRackUnit = (node: NodeInfo) => node.type !== 'nam' && lookFor(node.type, node.category).shape === 'rack';

export function RackModule({ node, selected, onSelect, onMenu }: ModuleProps) {
  const rig = useRig();
  const look = lookFor(node.type, node.category);
  const set = (p: ParamInfo) => (v: number) => rig.setParam(node.id, p.id, v);
  const readout = look.face === 'glass';
  const { dials, toggles, selectors, columns, size, lead } = moduleLayout(node.params, readout);
  return (
    <div
      className={`module module--${look.face ?? 'black'}${selected ? ' is-selected' : ''}${node.bypass ? ' is-bypassed' : ''}`}
      style={styleFor(look)}
      onPointerDown={onSelect}
    >
      <ModuleScrews />
      <div className="module__head">
        <UnitName node={node} onMenu={onMenu} className="module__title" />
      </div>
      <div className="module__body">
        {look.sliders ? (
          // A graphic EQ stood on end: its sliders lie on their sides, low to high from the top.
          <div className="module__sliders">
            {dials.map((p) => (
              <div key={p.id} className={`module__slider${p.id.startsWith('band') ? '' : ' module__slider--level'}`}>
                <span>{p.name}</span>
                <Fader param={p} onChange={set(p)} label={p.id.startsWith('band') ? `${p.name} Hz` : p.name} height={112} horizontal />
              </div>
            ))}
          </div>
        ) : (
          dials.length > 0 && (
            <div className={`module__dials module__dials--${columns}`}>
              {dials.map((p, i) => (
                <div key={p.id} className={`module__control${lead && i === 0 ? ' module__control--lead' : ''}`}>
                  <ParamControl ticks param={p} onChange={set(p)} look={look.knob} size={lead && i === 0 ? lead : size} />
                  {readout && <span className="module__lcd">{formatValue(p, p.value)}</span>}
                </div>
              ))}
            </div>
          )
        )}
        {toggles.length + selectors.length > 0 && (
          <div className="module__switches">
            {toggles.map((p) => (
              <ToggleSwitch key={p.id} param={p} onChange={set(p)} />
            ))}
            {selectors.map((p) => (
              <ChoiceSelector key={p.id} param={p} onChange={set(p)} />
            ))}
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
