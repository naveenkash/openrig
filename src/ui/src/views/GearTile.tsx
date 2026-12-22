// One model in a list of gear: its picture over its name.
import { gearTileClass, gearTileNameClass } from '../ui/classes';
import type { GearInfo } from '../bridge/types';
import { aboutGear } from '../gear/about';
import { freshNode, GearPicture } from '../gear/GearPicture';
import { endDrag, startDrag } from '../state/dnd';
import { StillRig } from '../state/rig';

interface GearTileProps {
  gear: GearInfo;
  current?: boolean; // the model in the slot being looked at
  onPick: () => void;
  onDoublePick?: () => void;
  onKeyPick?: () => void; // Enter or Space, if it does more than a click
}

export function GearTile({ gear, current, onPick, onDoublePick, onKeyPick = onPick }: GearTileProps) {
  return (
    <div
      role="button"
      tabIndex={0}
      draggable
      className={`${gearTileClass} ${current ? 'is-current' : ''}`}
      title={aboutGear(gear)}
      aria-label={gear.name}
      aria-current={current || undefined}
      onClick={onPick}
      onDoubleClick={onDoublePick}
      onKeyDown={(e) => {
        if (e.key !== 'Enter' && e.key !== ' ') return;
        e.preventDefault();
        onKeyPick();
      }}
      onDragStart={(e) => startDrag(e, { kind: 'gear', type: gear.type, category: gear.category })}
      onDragEnd={() => endDrag()}
    >
      <span className="h-66 grid place-items-center" data-drag-picture>
        <StillRig>
          <GearPicture node={freshNode(gear)} width={100} height={62} />
        </StillRig>
      </span>
      <span className={gearTileNameClass}>{gear.name}</span>
    </div>
  );
}
