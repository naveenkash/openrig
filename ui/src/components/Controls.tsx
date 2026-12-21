// Small shared controls: toggle switch, stepped selector, footswitch, LED,
// and ParamControl, which picks the right control for a parameter.
import type { ParamInfo } from '../bridge/types';
import { Knob, type KnobStyle } from './Knob';
import { FootswitchArt, ToggleArt } from './KnobArt';
import { formatValue } from './paramMath';

// An LED in a bezel; its glow spills onto the panel when lit.
export function Led({ on, color = 'red', size = 10 }: { on: boolean; color?: string; size?: number }) {
  return (
    <span className={`led led--${color}${on ? ' is-on' : ''}`} style={{ width: size, height: size }} aria-hidden="true">
      <span className="led__lens" />
    </span>
  );
}

export function ToggleSwitch({ param, onChange, label }: { param: ParamInfo; onChange: (v: number) => void; label?: string }) {
  const on = param.value >= 0.5;
  return (
    <div className="toggle">
      <button
        type="button"
        role="switch"
        aria-checked={on}
        aria-label={label ?? param.name}
        className={`toggle__switch${on ? ' is-on' : ''}`}
        onClick={() => onChange(on ? 0 : 1)}
      >
        <ToggleArt />
      </button>
      <div className="knob__label">{label ?? param.name}</div>
    </div>
  );
}

// A rocker power switch: pressed in at the top (I) when on, where its lamp shows.
export function Rocker({ on, onToggle, label, disabled }: { on: boolean; onToggle: () => void; label: string; disabled?: boolean }) {
  return (
    <button
      type="button"
      role="switch"
      aria-checked={on}
      aria-label={label}
      title={label}
      disabled={disabled}
      className={`rocker${on ? ' is-on' : ''}`}
      onClick={onToggle}
    >
      <span className="rocker__paddle">
        <span className="rocker__mark rocker__mark--on" />
        <span className="rocker__mark rocker__mark--off" />
      </span>
    </button>
  );
}

export function ChoiceSelector({ param, onChange, label }: { param: ParamInfo; onChange: (v: number) => void; label?: string }) {
  const choices = param.choices ?? [];
  const index = Math.round(param.value);
  return (
    <div className="choice">
      <div className="choice__buttons" role="radiogroup" aria-label={label ?? param.name}>
        {choices.map((c, i) => (
          <button
            key={c}
            type="button"
            role="radio"
            aria-checked={i === index}
            className={`choice__button${i === index ? ' is-on' : ''}`}
            onClick={() => onChange(i)}
          >
            {c}
          </button>
        ))}
      </div>
      <div className="knob__label">{label ?? param.name}</div>
    </div>
  );
}

export function Footswitch({ on, onToggle, label }: { on: boolean; onToggle: () => void; label: string }) {
  return (
    <button
      type="button"
      className="footswitch"
      aria-pressed={on}
      aria-label={label}
      title={on ? 'On. Click to bypass' : 'Bypassed. Click to switch on'}
      onClick={onToggle}
    >
      <FootswitchArt />
    </button>
  );
}

export function ParamControl({
  param,
  onChange,
  look,
  size,
  ticks,
}: {
  param: ParamInfo;
  onChange: (v: number) => void;
  look?: KnobStyle;
  size?: number;
  ticks?: boolean;
}) {
  if (param.kind === 'toggle') return <ToggleSwitch param={param} onChange={onChange} />;
  if (param.kind === 'choice' && (param.choices?.length ?? 0) <= 4) return <ChoiceSelector param={param} onChange={onChange} />;
  return <Knob param={param} onChange={onChange} look={look} size={size} ticks={ticks} />;
}

export function ValueReadout({ param }: { param: ParamInfo }) {
  return <span className="readout">{formatValue(param, param.value)}</span>;
}
