// The knobs, the flip switch and the footswitch: pictures of modelled parts
// (tools/gearart/controls.py). A knob's picture holds every position it can
// stand in under one light, so the grip and the mark turn and the shine stays.
import { knobPosition } from './art';

export type DrawnKnob = 'amp' | 'gold' | 'cream' | 'pedal' | 'chrome' | 'rack';

export function KnobArt({ look, norm, angle }: { look: DrawnKnob; norm: number; angle: number }) {
  return (
    <span className="knob__art" aria-hidden="true">
      <span className="knob__shadow" />
      <span className={`knob__picture knob__picture--${look}`} style={{ backgroundPosition: knobPosition(norm) }} />
      {/* The rack knob's mark is lit in the unit's own colour. */}
      {look === 'rack' && (
        <svg className="knob__svg" viewBox="0 0 100 100">
          <line className="knob__inlay" x1="50" y1="5" x2="50" y2="36" strokeWidth="4.6" strokeLinecap="round" transform={`rotate(${angle} 50 50)`} />
        </svg>
      )}
    </span>
  );
}

export const ToggleArt = () => <span className="toggle__art" aria-hidden="true" />;

export const FootswitchArt = () => <span className="footswitch__art" aria-hidden="true" />;
