import { useState } from 'react';
import type { NodeInfo, ZoneInfo } from '../bridge/types';
import { ContextMenu } from '../components/ContextMenu';
import { ChevronIcon, PowerIcon } from '../components/icons';
import { zoneAccepts } from '../bridge/slots';
import { useRig } from '../state/rig';
import { sameFamily } from './GearHeader';
import { SlotMenu } from './SlotMenu';
import { useUnitMenu } from './useUnitMenu';

const partClass =
  'grid place-items-center p-0 border-0 bg-[#17181a] cursor-pointer hover:enabled:text-ink hover:enabled:bg-[#222326] disabled:opacity-40 disabled:cursor-default';

// One unit's part of the bar under a rack or the pedalboard: its power, its name and what it is based on, and arrows to
// the model before and after it in the list. The stage puts each one under its unit (GearStage).
export function ModuleStrip({ node, zone, selected }: { node: NodeInfo; zone: ZoneInfo; selected: boolean }) {
  const rig = useRig();
  const unitMenu = useUnitMenu();
  const options = rig.gear.filter((g) => zoneAccepts(zone, g.category) && sameFamily(g, node));
  const index = options.findIndex((g) => g.type === node.type);
  const basedOn = rig.gear.find((g) => g.type === node.type)?.basedOn;
  const step = (d: number) => {
    if (options.length < 2 || index < 0) return;
    void rig.replaceGear(node.id, options[(index + d + options.length) % options.length]!.type);
  };
  const [models, setModels] = useState<{ x: number; y: number } | null>(null);
  const [menu, setMenu] = useState<{ x: number; y: number } | null>(null);
  return (
    <div
      className={`group/strip @container absolute inset-y-4 flex gap-2 rounded-[4px] overflow-hidden text-muted [&.is-selected]:[box-shadow:0_0_0_1px_var(--select)] ${selected ? 'is-selected' : ''} ${node.bypass ? 'is-bypassed' : ''}`}
      onContextMenu={(e) => {
        e.preventDefault();
        rig.select({ kind: 'node', id: node.id });
        setMenu({ x: e.clientX, y: e.clientY });
      }}
    >
      <button
        type="button"
        className={`${partClass} w-34 @max-[150px]:w-24 flex-none text-path group-[.is-bypassed]/strip:text-faint`}
        aria-pressed={!node.bypass}
        aria-label={`${node.name} on/off`}
        title={node.bypass ? 'Bypassed. Click to switch it on' : 'On. Click to bypass'}
        onClick={() => rig.setBypass(node.id, !node.bypass)}
      >
        <PowerIcon />
      </button>
      <button
        type="button"
        className={`${partClass} -ml-2 flex-1 min-w-0 content-center px-4 @max-[150px]:px-1 text-center`}
        aria-haspopup="menu"
        title={`${node.name}${basedOn ? `, based on ${basedOn}` : ''}. Click to choose another model for this slot`}
        onClick={(e) => {
          rig.select({ kind: 'node', id: node.id });
          const r = e.currentTarget.getBoundingClientRect();
          setModels({ x: r.left, y: r.bottom + 4 });
        }}
      >
        <span className="max-w-full px-3 truncate text-[14px] leading-[17px] @max-[150px]:text-[11.5px] @max-[150px]:leading-[13px] @max-[150px]:whitespace-normal italic text-ink group-[.is-bypassed]/strip:text-muted">
          {node.name}
        </span>
        {basedOn && <span className="max-w-full truncate text-[10.5px] leading-[13px] text-muted @max-[150px]:hidden">Based on {basedOn}</span>}
      </button>
      <span className="w-24 @max-[150px]:w-18 @max-[100px]:hidden flex-none flex flex-col gap-2">
        <button
          className={`${partClass} flex-1 text-inherit`}
          type="button"
          aria-label="Previous model"
          title="Previous model in this slot"
          disabled={options.length < 2}
          onClick={() => step(-1)}
        >
          <ChevronIcon dir="up" />
        </button>
        <button
          className={`${partClass} flex-1 text-inherit`}
          type="button"
          aria-label="Next model"
          title="Next model in this slot"
          disabled={options.length < 2}
          onClick={() => step(1)}
        >
          <ChevronIcon dir="down" />
        </button>
      </span>
      {models && <SlotMenu {...models} zone={zone} node={node} onClose={() => setModels(null)} />}
      {menu && <ContextMenu {...menu} items={unitMenu(node)} onClose={() => setMenu(null)} />}
    </div>
  );
}
