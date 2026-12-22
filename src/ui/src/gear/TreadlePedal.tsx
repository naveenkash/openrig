import { useRef, useState, type CSSProperties, type PointerEvent } from 'react';
import type { ParamInfo } from '../bridge/types';
import { Led } from '../components/Controls';
import { Knob } from '../components/Knob';
import { useMidiLearn, useParamTarget } from '../components/MidiLearn';
import { formatValue, fromNormalised, toNormalised } from '../components/paramMath';
import { useRig } from '../state/rig';
import { UnitName, type UnitProps, useNodeActions } from './faceParts';

// A slide switch: a thumb in a slot, one stop under each legend.
function SlideSwitch({ stops, at, onPick, label }: { stops: string[]; at: number; onPick: (i: number) => void; label: string }) {
  return (
    <div className="slide" role="radiogroup" aria-label={label} style={{ '--stops': stops.length, '--at': at } as CSSProperties}>
      <div className="slide__legends">
        {stops.map((name, i) => (
          <button
            key={name}
            type="button"
            role="radio"
            aria-checked={at === i}
            className={`slide__legend${at === i ? ' is-on' : ''}`}
            onClick={() => onPick(i)}
          >
            {name}
          </button>
        ))}
      </div>
      <button type="button" className="slide__slot" tabIndex={-1} aria-hidden="true" onClick={() => onPick((at + 1) % stops.length)}>
        <span className="slide__thumb" />
      </button>
    </div>
  );
}

// The rocker, seen from above: drag it toe-down for
// more, heel-down for less. It tips as it moves.
function Treadle({ param, onChange }: { param: ParamInfo; onChange: (v: number) => void }) {
  const drag = useRef<{ y: number; n: number } | null>(null);
  const [active, setActive] = useState(false);
  const learn = useMidiLearn(useParamTarget(param.id));
  const n = toNormalised(param, param.value);
  const setNorm = (next: number) => {
    const value = fromNormalised(param, Math.max(0, Math.min(1, next)));
    if (value !== param.value) onChange(value);
  };
  return (
    <div
      className={`treadle${active ? ' is-active' : ''}${learn.learning ? ' is-learning' : ''}`}
      role="slider"
      tabIndex={0}
      aria-label={param.name}
      aria-valuemin={param.min}
      aria-valuemax={param.max}
      aria-valuenow={param.value}
      aria-valuetext={formatValue(param, param.value)}
      title={`${param.name}: drag up for toe down, down for heel down`}
      style={{ '--tip': n } as CSSProperties}
      onPointerDown={(e: PointerEvent<HTMLDivElement>) => {
        e.currentTarget.setPointerCapture(e.pointerId);
        drag.current = { y: e.clientY, n };
        setActive(true);
      }}
      onPointerMove={(e) => drag.current && setNorm(drag.current.n + (drag.current.y - e.clientY) / (e.shiftKey ? 900 : 180))}
      onPointerUp={() => {
        drag.current = null;
        setActive(false);
      }}
      onPointerCancel={() => {
        drag.current = null;
        setActive(false);
      }}
      onDoubleClick={() => onChange(param.default)}
      onWheel={(e) => setNorm(n - e.deltaY / 1200)}
      onKeyDown={(e) => {
        const step = e.shiftKey ? 0.01 : 0.05;
        if (e.key === 'ArrowUp' || e.key === 'ArrowRight') setNorm(n + step);
        else if (e.key === 'ArrowDown' || e.key === 'ArrowLeft') setNorm(n - step);
        else return;
        e.preventDefault();
      }}
      onContextMenu={learn.onContextMenu}
    >
      <div className="treadle__pad">
        <span className="treadle__word treadle__word--left">Output</span>
        <span className="treadle__word treadle__word--right">Input</span>
      </div>
      <span className="treadle__value">{formatValue(param, param.value)}</span>
      {learn.menu}
    </div>
  );
}

// A wah, a volume pedal or a pitch bend: a cast rocker pedal seen from above, its lead in
// on the right and out on the left. The toe plate has the lamp, the slide
// switch and the trimmers; the rubber treadle is the control.
export function TreadlePedal({ node, selected, onSelect, onMenu }: UnitProps) {
  const rig = useRig();
  const { set } = useNodeActions(node);
  const p = (id: string) => node.params.find((x) => x.id === id);
  const wah = node.type === 'wah';
  const rocker = p(wah ? 'pedal' : 'position');
  const mode = p('mode');
  const taper = p('taper');
  const auto = !!mode && mode.value >= 0.5;
  // The knobs on the toe plate: every dial but the one under the foot.
  const trims = node.params.filter((x) => x !== rocker && (x.kind === 'continuous' || (x.choices?.length ?? 0) > 4));
  return (
    <div className={`pedal-rocker${selected ? ' is-selected' : ''}${node.bypass ? ' is-bypassed' : ''}`} onPointerDown={onSelect}>
      {(['in', 'out'] as const).map((side) => (
        <span key={side} className={`pedal-rocker__lead pedal-rocker__lead--${side}`} aria-hidden="true">
          <span className="pedal-rocker__cable" />
          <span className="pedal-rocker__spring" />
          <span className="pedal-rocker__barrel" />
          <span className="pedal-rocker__elbow" />
        </span>
      ))}
      <div className="pedal-rocker__body">
        <div className="pedal-rocker__toe">
          <div className="pedal-rocker__row">
            <Led on={!node.bypass} color="red" size={10} />
            {wah && mode ? (
              <SlideSwitch
                label="Wah"
                stops={['On', 'Auto', 'Off']}
                at={node.bypass ? 2 : auto ? 1 : 0}
                onPick={(i) => {
                  if (i === 2) return rig.setBypass(node.id, true);
                  if (node.bypass) rig.setBypass(node.id, false);
                  if ((i === 1) !== auto) set(mode)(i);
                }}
              />
            ) : (
              <SlideSwitch label={node.name} stops={['On', 'Off']} at={node.bypass ? 1 : 0} onPick={(i) => rig.setBypass(node.id, i === 1)} />
            )}
          </div>
          <div className="pedal-rocker__trims">
            {trims.map((t) => (
              <span key={t.id} className={t.id === 'sensitivity' && !auto ? 'is-idle' : undefined}>
                <Knob param={t} onChange={set(t)} look="chrome" size={26} />
              </span>
            ))}
            {taper && <SlideSwitch label="Taper" stops={taper.choices ?? []} at={Math.round(taper.value)} onPick={(i) => set(taper)(i)} />}
          </div>
        </div>
        {rocker && <Treadle param={rocker} onChange={set(rocker)} />}
        <div className="pedal-rocker__heel">
          <UnitName node={node} onMenu={onMenu} className="pedal-rocker__name" />
          <div className="pedal-rocker__brand">OpenRig</div>
        </div>
      </div>
    </div>
  );
}
