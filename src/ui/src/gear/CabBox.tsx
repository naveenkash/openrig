// A speaker cabinet from the front: grille cloth, corners and the speakers fitted.
import type { ReactNode } from 'react';
import type { NodeInfo } from '../bridge/types';
import { SpeakerArt } from './CabArt';
import { Corners, styleFor } from './faceParts';
import { conesFor, lookFor } from './looks';

export function CabBox({ node, compact, children }: { node: NodeInfo; compact?: boolean; children?: ReactNode }) {
  const look = lookFor(node.type, node.category);
  const cones = conesFor(node.status);
  const on = node.params.find((p) => p.id === 'on');
  const off = node.bypass || (on ? on.value < 0.5 : false);
  // The speaker fitted in each cone. An IR file's is part of the file, so its cones stay plain.
  const speakers = Array.from({ length: cones }, (_, i) => node.params.find((p) => p.id === `speaker${i + 1}`));
  return (
    <div className={`cab-box cab-box--${cones}${compact ? ' cab-box--compact' : ''}${off ? ' is-bypassed' : ''}`} style={styleFor(look)}>
      <Corners />
      <div className="cab-box__front">
        <div className="cab-box__grille">
          {speakers.map((speaker, i) => (
            <span key={i} className={`cab-box__cone${speaker ? ' cab-box__cone--fitted' : ''}`}>
              {speaker && <SpeakerArt index={Math.round(speaker.value)} />}
            </span>
          ))}
        </div>
        <span className={`cab-box__logo logo logo--${look.logo ?? 'block'}`}>OpenRig</span>
        {children}
      </div>
    </div>
  );
}
