import { useState } from 'react';
import type { NodeInfo, ZoneInfo } from '../bridge/types';
import { ChevronIcon, PowerIcon } from '../components/icons';
import { zoneAccepts } from '../bridge/slots';
import { useRig } from '../state/rig';
import { sameFamily } from './GearHeader';
import { SlotMenu } from './SlotMenu';

const stripButtonClass =
  'grid place-items-center p-0 border-0 [background:none] cursor-pointer hover:enabled:text-ink hover:enabled:[background:rgba(255,255,255,0.05)] disabled:opacity-30 disabled:cursor-default';

// Under each unit in a rack or on the pedalboard: its power, its name, and arrows to the model before and after it in the list.
export function ModuleStrip({ node, zone, selected }: { node: NodeInfo; zone: ZoneInfo; selected: boolean }) {
  const rig = useRig();
  const options = rig.gear.filter((g) => zoneAccepts(zone, g.category) && sameFamily(g, node));
  const index = options.findIndex((g) => g.type === node.type);
  const step = (d: number) => {
    if (options.length < 2 || index < 0) return;
    void rig.replaceGear(node.id, options[(index + d + options.length) % options.length]!.type);
  };
  const [menu, setMenu] = useState<{ x: number; y: number } | null>(null);
  return (
    <div
      className={`group/strip h-40 w-0 min-w-[calc(100%_-_6px)] mx-3 mt-7 flex items-stretch rounded-[4px] overflow-hidden text-muted [background:linear-gradient(#26272c,#17181b)] [box-shadow:0_0_0_1px_#000,inset_0_1px_0_rgba(255,255,255,0.09),0_3px_6px_rgba(0,0,0,0.5)] [&.is-selected]:[box-shadow:0_0_0_1px_var(--select),inset_0_1px_0_rgba(255,255,255,0.09),0_3px_6px_rgba(0,0,0,0.5)] in-[.pedal-slot]:mx-[-8px] in-[.pedal-slot]:mt-26 in-[.pedal-slot]:min-w-[calc(100%_+_16px)] ${selected ? 'is-selected' : ''} ${node.bypass ? 'is-bypassed' : ''}`}
    >
      <button
        type="button"
        className={`${stripButtonClass} w-38 flex-none text-path group-[.is-bypassed]/strip:text-faint`}
        aria-pressed={!node.bypass}
        aria-label={`${node.name} on/off`}
        title={node.bypass ? 'Bypassed. Click to switch it on' : 'On. Click to bypass'}
        onClick={() => rig.setBypass(node.id, !node.bypass)}
      >
        <PowerIcon />
      </button>
      <button
        type="button"
        className="flex-1 min-w-0 truncate text-left py-0 px-6 border-0 [background:none] cursor-pointer text-[14px] italic text-ink group-[.is-bypassed]/strip:text-muted hover:[background:rgba(255,255,255,0.05)]"
        aria-haspopup="menu"
        title={`${node.name}. Click to choose another model for this slot`}
        onClick={(e) => {
          rig.select({ kind: 'node', id: node.id });
          const r = e.currentTarget.getBoundingClientRect();
          setMenu({ x: r.left, y: r.bottom + 4 });
        }}
      >
        {node.name}
      </button>
      {menu && <SlotMenu {...menu} zone={zone} node={node} onClose={() => setMenu(null)} />}
      <span className="w-26 flex-none flex flex-col [border-left:1px_solid_#000]">
        <button
          className={`${stripButtonClass} flex-1 text-inherit`}
          type="button"
          aria-label="Previous model"
          title="Previous model in this slot"
          disabled={options.length < 2}
          onClick={() => step(-1)}
        >
          <ChevronIcon dir="up" />
        </button>
        <button
          className={`${stripButtonClass} flex-1 text-inherit [&&]:[border-top:1px_solid_#000]`}
          type="button"
          aria-label="Next model"
          title="Next model in this slot"
          disabled={options.length < 2}
          onClick={() => step(1)}
        >
          <ChevronIcon dir="down" />
        </button>
      </span>
    </div>
  );
}
