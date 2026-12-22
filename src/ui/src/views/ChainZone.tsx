// One section of the chain strip: its blocks in order, and what can be dropped among them.
import { zoneMarkerClass } from '../ui/classes';
import { useRef, useState, type DragEvent } from 'react';
import type { NodeInfo, ZoneInfo } from '../bridge/types';
import { lookFor } from '../gear/looks';
import { GearPicture } from '../gear/GearPicture';
import { zoneAccepts } from '../bridge/slots';
import { currentDrag, endDrag, markDropped, startDrag, useDrag } from '../state/dnd';
import { useRig } from '../state/rig';
import { useSetting } from '../state/settings';

export function Zone({ zone, compact, onMenu }: { zone: ZoneInfo; compact: boolean; onMenu: (e: React.MouseEvent, n: NodeInfo) => void }) {
  const rig = useRig();
  const drag = useDrag();
  const [insertAt, setInsertAt] = useState<number | null>(null);
  const listRef = useRef<HTMLDivElement>(null);
  const nodes = zone.nodes.map((id) => rig.node(id)).filter((n): n is NodeInfo => !!n);
  const full = nodes.length >= zone.capacity;
  const single = zone.capacity === 1;
  // Gear dropped on an amp or cab swaps it. The single chain's cab zone
  // also has a + slot for a second cab.
  const swaps = single || zone.role === 'cab';

  const canTake = (() => {
    if (!drag || !zoneAccepts(zone, drag.category)) return false;
    if (drag.kind === 'node' && drag.fromZone === zone.id) return true;
    return !full || (swaps && drag.kind === 'gear');
  })();

  const indexFor = (e: DragEvent) => {
    const items = [...(listRef.current?.querySelectorAll<HTMLElement>('[data-thumb]') ?? [])];
    for (let i = 0; i < items.length; i++) {
      const r = items[i]!.getBoundingClientRect();
      if (e.clientX < r.left + r.width / 2) return i;
    }
    return items.length;
  };

  const onDragOver = (e: DragEvent) => {
    if (!canTake) return;
    e.preventDefault();
    e.dataTransfer.dropEffect = 'move';
    setInsertAt(indexFor(e));
  };
  const onDrop = (e: DragEvent) => {
    e.preventDefault();
    const item = currentDrag();
    setInsertAt(null);
    if (!item || !canTake) return;
    markDropped();
    const index = indexFor(e);
    if (item.kind === 'gear') {
      const onPlus = (e.target as HTMLElement).closest('.zone__empty') !== null;
      const over = (e.target as HTMLElement).closest('[data-thumb]');
      const thumbs = [...(listRef.current?.querySelectorAll('[data-thumb]') ?? [])];
      const hit = nodes[Math.max(0, over ? thumbs.indexOf(over) : 0)];
      if (swaps && hit && (full || !onPlus)) void rig.replaceGear(hit.id, item.type);
      else void rig.addGear(zone.id, item.type, index);
    } else {
      void rig.moveGear(item.id, zone.id, index);
    }
  };

  const selected = rig.selection.kind === 'zone' && rig.selection.zone === zone.id;
  return (
    <div
      className={`zone group/zone flex flex-col items-center gap-5 px-8 pt-5 pb-6 rounded-[10px] [border:1px_dashed_transparent] relative z-1 [transition:background-color_0.15s,border-color_0.15s,opacity_0.15s] [&.is-target]:border-[rgba(242,193,78,0.7)] [&.is-target]:[background:rgba(242,193,78,0.07)] [&.is-dimmed]:opacity-40 [&.is-compact]:px-5 [&.is-compact]:pt-5 [&.is-compact]:pb-4 is-${zone.role} is-${zone.stage} ${compact ? 'is-compact' : ''} ${canTake ? 'is-target' : ''} ${drag && !canTake ? 'is-dimmed' : ''}`}
      onDragOver={onDragOver}
      onDragLeave={() => setInsertAt(null)}
      onDrop={onDrop}
      data-zone={zone.id}
      title={compact ? zone.label : undefined}
    >
      {!compact && <div className="font-display text-[11px] leading-[13px] font-bold tracking-[0.16em] uppercase text-faint">{zone.label}</div>}
      <div className="flex items-center gap-8 min-h-76 group-[.is-compact]/zone:min-h-56 group-[.is-compact]/zone:gap-4" ref={listRef}>
        {nodes.map((n, i) => (
          <div key={n.id} className="flex items-center gap-8 group-[.is-compact]/zone:gap-4">
            {insertAt === i && !swaps && <div className={zoneMarkerClass} />}
            <Thumb node={n} zone={zone.id} onMenu={onMenu} />
          </div>
        ))}
        {insertAt === nodes.length && !swaps && nodes.length > 0 && <div className={zoneMarkerClass} />}
        {!full && (
          <button
            type="button"
            className={`zone__empty [&&]:group-[.is-target]/zone:border-path [&&]:group-[.is-target]/zone:text-path w-36 h-50 [border:1px_dashed_#3d4049] rounded-[7px] bg-[rgba(12,12,14,0.9)] text-[#5f636d] cursor-pointer text-[18px] [transition:border-color_0.15s,color_0.15s] hover:border-[#6b707a] hover:text-ink [&.is-selected]:border-select [&.is-selected]:text-select group-[.is-compact]/zone:w-26 group-[.is-compact]/zone:h-38 group-[.is-compact]/zone:text-[15px] group-[.is-compact]/zone:rounded-[6px] ${selected ? 'is-selected' : ''}`}
            title={`Add to ${zone.label}`}
            aria-label={`Add to ${zone.label}`}
            onClick={() => rig.select({ kind: 'zone', zone: zone.id })}
          >
            +
          </button>
        )}
      </div>
    </div>
  );
}

// The room a block's picture has on the chain strip. An amp head is long and low, so it gets more width.
const THUMB = { width: 92, height: 58 };

const AMP_THUMB = { width: 128, height: 58 };

function Thumb({ node, zone, onMenu }: { node: NodeInfo; zone: string; onMenu: (e: React.MouseEvent, n: NodeInfo) => void }) {
  const rig = useRig();
  const look = lookFor(node.type, node.category);
  const [cabsOff] = useSetting('cabBypass', false);
  const selected = rig.selection.kind === 'node' && rig.selection.id === node.id;
  return (
    <div
      role="button"
      tabIndex={0}
      data-thumb
      draggable
      className={`group/thumb flex flex-col items-center gap-5 [background:none] border-0 px-3 pt-4 pb-2 cursor-grab rounded-[8px] relative [transition:background-color_0.15s] hover:[background:rgba(255,255,255,0.04)] group-[.is-compact]/zone:py-2 group-[.is-compact]/zone:px-1 is-${look.shape} ${selected ? 'is-selected' : ''} ${node.bypass || (cabsOff && node.category === 'cab') ? 'is-bypassed' : ''}`}
      title={node.name}
      aria-label={`${node.name}${node.bypass ? ' (bypassed)' : ''}`}
      onClick={() => rig.select({ kind: 'node', id: node.id })}
      onKeyDown={(e) => (e.key === 'Enter' || e.key === ' ') && rig.select({ kind: 'node', id: node.id })}
      onContextMenu={(e) => onMenu(e, node)}
      onDragStart={(e) => startDrag(e, { kind: 'node', id: node.id, category: node.category, fromZone: zone })}
      onDragEnd={(e) => {
        const { dropped } = endDrag();
        // Dragging a block off the chain removes it, as in the reference app.
        if (!dropped && e.dataTransfer.dropEffect === 'none' && isOutsideChain(e.clientX, e.clientY)) void rig.removeGear(node.id);
      }}
    >
      <span className="thumbBody block relative [transition:transform_0.15s_var(--ease-out),filter_0.15s] group-hover/thumb:[transform:translateY(-2px)] group-active/thumb:[transform:translateY(0)_scale(0.97)] group-[.is-selected]/thumb:[filter:drop-shadow(0_0_6px_rgba(242,193,78,0.65))] group-[.is-compact]/zone:[zoom:0.72]">
        <GearPicture node={node} {...(look.shape === 'amp' ? AMP_THUMB : THUMB)} />
        {node.bypass && (
          <span className="absolute left-[50%] top-[50%] [transform:translate(-50%,-50%)] font-display font-extrabold text-[10px] tracking-[0.12em] text-[#ddd] bg-[rgba(0,0,0,0.7)] py-1 px-4 rounded-[3px] pointer-events-none">
            OFF
          </span>
        )}
      </span>
      <span className="truncate text-[10.5px] font-semibold text-muted max-w-84 bg-[rgba(10,10,12,0.85)] py-1 px-5 rounded-[3px] group-[.is-selected]/thumb:text-[#1c1503] group-[.is-selected]/thumb:[background:var(--select)] group-[.is-compact]/zone:hidden">
        {node.name}
      </span>
    </div>
  );
}

function isOutsideChain(x: number, y: number): boolean {
  const chain = document.querySelector('.chain')?.getBoundingClientRect();
  if (!chain) return false;
  // Browsers report 0,0 for drops outside the window.
  if (x === 0 && y === 0) return true;
  return y < chain.top - 20 || y > chain.bottom + 20;
}
