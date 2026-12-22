// Miniature renders of gear for the chain strip and the gear browser: the
// same materials and colours as the full faceplates, simplified to a few
// details that read at 30-70 px.
import type { CSSProperties } from 'react';
import type { Category } from '../bridge/types';
import { MiniFootswitch, MiniKnob } from '../components/KnobArt';
import { styleFor } from './Faceplates';
import { lookFor } from './looks';

interface MiniProps {
  type: string;
  category: Category;
  knobs?: number;
  cones?: number;
  scale?: number;
}

export function MiniGear({ type, category, knobs = 3, cones, scale = 1 }: MiniProps) {
  const look = lookFor(type, category);
  const style = { ...styleFor(look), '--mini': scale } as CSSProperties;
  const dots = Math.max(1, Math.min(knobs, 6));
  switch (look.shape) {
    case 'pedal':
      // A wah or a volume pedal is a rocker: toe plate, ribbed treadle, heel.
      if (type === 'wah' || type === 'volume')
        return (
          <span className="mini mini--rocker" style={style}>
            <span className="mini__led" />
            <span className="mini__tread" />
          </span>
        );
      return (
        <span className={`mini mini--pedal finish-${look.finish ?? 'gloss'}`} style={style}>
          <span className="mini__knobs">
            {Array.from({ length: Math.min(dots, 4) }, (_, i) => (
              <MiniKnob key={i} look={look.knob} index={i} />
            ))}
          </span>
          <span className="mini__led" />
          <MiniFootswitch />
        </span>
      );
    case 'amp':
      return (
        <span className="mini mini--amp" style={style}>
          <span className="mini__handle" />
          <span className="mini__grille" />
          <span className={`mini__panel amp-panel--${look.panel ?? 'black'}`}>
            {Array.from({ length: dots }, (_, i) => (
              <MiniKnob key={i} look={look.knob} index={i} />
            ))}
          </span>
        </span>
      );
    case 'cab': {
      const n = cones ?? 4;
      return (
        <span className={`mini mini--cab mini--cab-${n}`} style={style}>
          <span className="mini__cloth">
            {Array.from({ length: n }, (_, i) => (
              <span key={i} className="mini__cone" />
            ))}
          </span>
        </span>
      );
    }
    case 'rack':
      return (
        <span className="mini mini--rack" style={style}>
          {Array.from({ length: Math.min(dots, 5) }, (_, i) => (
            <MiniKnob key={i} look="rack" index={i} />
          ))}
          <span className="mini__led mini__led--blue" />
        </span>
      );
  }
}
