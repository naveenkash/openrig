// One section of the chain strip: its blocks in order, and what can be dropped among them.
import { useEffect, useRef, useState, type DragEvent } from 'react';
import type { NodeInfo, ZoneInfo } from '../bridge/types';
import { lookFor } from '../gear/looks';
import { GearPicture } from '../gear/GearPicture';
import { endDrag, markDropped, startDrag, useDrag } from '../state/dnd';
import { dropAt, dropInto, landing, type Drop } from '../state/drop';
import { useRig } from '../state/rig';
import { useSetting } from '../state/settings';
import { ThroughIcon } from './ChainIcons';

// Where to open the list of gear for a section, and what the pick does there.
export interface Picking {
  x: number;
  y: number;
  zone: ZoneInfo;
  node?: NodeInfo;
  index?: number;
}

interface ZoneProps {
  zone: ZoneInfo;
  compact: boolean;
  onMenu: (e: React.MouseEvent, node: NodeInfo, zone: ZoneInfo) => void;
  onPick: (picking: Picking) => void;
}

export function Zone({ zone, compact, onMenu, onPick }: ZoneProps) {
  const rig = useRig();
  const drag = useDrag();
  const [spot, setSpot] = useState<Drop | null>(null);
  const row = useRef<HTMLDivElement>(null);
  const nodes = zone.nodes.map((id) => rig.node(id)).filter((n): n is NodeInfo => !!n);
  const can = landing(zone, drag);
  const fits = can.insert || can.replace;
  const spotFor = (e: DragEvent) =>
    dropAt(
      [...(row.current?.querySelectorAll('[data-thumb]') ?? [])].map((el) => el.getBoundingClientRect()),
      e.clientX,
      can,
    );
  const selected = rig.selection.kind === 'zone' && rig.selection.zone === zone.id;
  const gapAt = (i: number) => spot?.on === 'gap' && spot.index === i;
  return (
    <div
      className={`zone group/zone flex flex-col items-center gap-5 px-4 pt-5 pb-6 relative z-1 [transition:filter_0.15s] [&.is-dimmed]:[filter:brightness(0.4)] [&.is-compact]:px-5 [&.is-compact]:pb-4 is-${zone.role} is-${zone.stage} ${compact ? 'is-compact' : ''} ${fits ? 'is-target' : ''} ${drag && !fits ? 'is-dimmed' : ''}`}
      onDragOver={(e) => {
        if (!fits) return;
        e.preventDefault();
        e.dataTransfer.dropEffect = 'move';
        const next = spotFor(e);
        setSpot((was) => (was?.on === next?.on && was?.index === next?.index ? was : next));
      }}
      onDragLeave={(e) => {
        if (!e.currentTarget.contains(e.relatedTarget as Node)) setSpot(null);
      }}
      onDrop={(e) => {
        e.preventDefault();
        const at = spotFor(e);
        setSpot(null);
        if (!drag || !at) return;
        markDropped();
        dropInto(rig, zone, drag, at);
      }}
      data-zone={zone.id}
      title={compact ? zone.label : undefined}
    >
      {/* The section's name shows while there is something in hand to put in it. */}
      {!compact && (
        <div className="font-display text-[11px] leading-[13px] font-bold tracking-[0.16em] uppercase text-white whitespace-nowrap opacity-0 [transition:opacity_0.15s] group-[.is-target]/zone:opacity-90">
          {zone.label}
        </div>
      )}
      <div
        className="flex items-start gap-8 min-h-90 group-[.is-compact]/zone:items-center group-[.is-compact]/zone:min-h-56 group-[.is-compact]/zone:gap-8"
        ref={row}
      >
        {nodes.map((n, i) => (
          <div key={n.id} className="relative">
            {gapAt(i) && <Marker side="before" />}
            <Thumb node={n} zone={zone} replacing={spot?.on === 'unit' && spot.index === i} onMenu={onMenu} />
            {i === nodes.length - 1 && gapAt(nodes.length) && <Marker side="after" />}
          </div>
        ))}
        {nodes.length === 0 && (
          <button
            type="button"
            className={`zone__empty size-40 mt-18 grid place-items-center p-0 rounded-[7px] cursor-pointer text-[#8d9097] bg-[#111214] [border:1.5px_solid_#55585f] [transition:color_0.12s,border-color_0.12s,box-shadow_0.12s] hover:text-[#e6e6e6] hover:border-[#a3a6ad] group-[.is-compact]/zone:size-32 group-[.is-compact]/zone:mt-0 [&.is-selected]:text-white [&.is-selected]:border-select [&.is-selected]:[box-shadow:0_0_10px_rgba(242,193,78,0.35)] [&&]:group-[.is-target]/zone:border-white [&&]:group-[.is-target]/zone:text-white [&&]:[&.is-over]:bg-white [&&&]:[&.is-over]:text-[#111214] [&&]:[&.is-over]:[box-shadow:0_0_14px_rgba(255,255,255,0.7)] ${selected ? 'is-selected' : ''} ${spot ? 'is-over' : ''}`}
            title={`${zone.label}: empty. Drag gear here, or right-click to choose some`}
            aria-label={`Add to ${zone.label}`}
            onClick={() => rig.select({ kind: 'zone', zone: zone.id })}
            onContextMenu={(e) => {
              e.preventDefault();
              onPick({ x: e.clientX, y: e.clientY, zone });
            }}
          >
            <ThroughIcon />
          </button>
        )}
      </div>
    </div>
  );
}

// Between two blocks, where the one in hand will go. It takes no room, so nothing moves under the pointer.
function Marker({ side }: { side: 'before' | 'after' }) {
  return (
    <span
      className={`absolute top-6 h-64 w-4 rounded-[2px] bg-white z-2 pointer-events-none [box-shadow:0_0_12px_2px_rgba(255,255,255,0.7)] group-[.is-compact]/zone:-top-2 group-[.is-compact]/zone:h-50 ${side === 'before' ? 'left-[-6px]' : 'right-[-6px]'}`}
      aria-hidden="true"
    />
  );
}

// The room a block's picture has on the chain strip. An amp head is long and low, so it gets more width.
const THUMB = { width: 92, height: 58 };

const AMP_THUMB = { width: 128, height: 58 };

function Thumb({ node, zone, replacing, onMenu }: { node: NodeInfo; zone: ZoneInfo; replacing: boolean; onMenu: ZoneProps['onMenu'] }) {
  const rig = useRig();
  const look = lookFor(node.type, node.category);
  const [cabsOff] = useSetting('cabBypass', false);
  const selected = rig.selection.kind === 'node' && rig.selection.id === node.id;
  const ref = useRef<HTMLDivElement>(null);
  // Chosen anywhere else, it comes into view here.
  useEffect(() => {
    if (selected) ref.current?.scrollIntoView({ block: 'nearest', inline: 'nearest' });
  }, [selected]);
  return (
    <div
      role="button"
      tabIndex={0}
      data-thumb
      ref={ref}
      draggable
      className={`group/thumb flex flex-col items-center gap-3 [background:none] [border:1px_solid_transparent] px-5 pt-8 pb-3 cursor-grab rounded-[7px] relative [transition:background-color_0.15s,border-color_0.15s] hover:[background:rgba(255,255,255,0.05)] group-[.is-compact]/zone:py-4 group-[.is-compact]/zone:px-3 [&&]:[&.is-selected]:[background:linear-gradient(#6b4712,#45300f)] [&&]:[&.is-selected]:border-[#f6a623] [&.is-selected]:[box-shadow:0_0_12px_rgba(246,166,35,0.35)] [&&&]:[&.is-over]:border-white [&&]:[&.is-over]:[box-shadow:0_0_0_1px_#fff,0_0_16px_rgba(255,255,255,0.55)] is-${look.shape} ${selected ? 'is-selected' : ''} ${replacing ? 'is-over' : ''} ${node.bypass || (cabsOff && node.category === 'cab') ? 'is-bypassed' : ''}`}
      title={node.name}
      aria-label={`${node.name}${node.bypass ? ' (bypassed)' : ''}`}
      onClick={() => rig.select({ kind: 'node', id: node.id })}
      onKeyDown={(e) => {
        if (e.key === 'Enter' || e.key === ' ') rig.select({ kind: 'node', id: node.id });
        if (e.key === 'Delete' || e.key === 'Backspace') void rig.removeGear(node.id);
      }}
      onContextMenu={(e) => onMenu(e, node, zone)}
      onDragStart={(e) => startDrag(e, { kind: 'node', id: node.id, category: node.category, fromZone: zone.id })}
      onDragEnd={(e) => {
        const { dropped } = endDrag();
        // Dragging a block off the chain removes it, as in the reference app.
        if (!dropped && e.dataTransfer.dropEffect === 'none' && isOutsideChain(e.clientX, e.clientY)) void rig.removeGear(node.id);
      }}
    >
      <span
        data-drag-picture
        className="thumbBody block relative [transition:transform_0.15s_var(--ease-out)] group-hover/thumb:[transform:translateY(-1px)] group-active/thumb:[transform:scale(0.97)] group-[.is-compact]/zone:[zoom:0.72]"
      >
        <GearPicture node={node} {...(look.shape === 'amp' ? AMP_THUMB : THUMB)} />
        {node.bypass && (
          <span className="absolute left-[50%] top-[50%] [transform:translate(-50%,-50%)] font-display font-extrabold text-[10px] tracking-[0.12em] text-[#ddd] bg-[rgba(0,0,0,0.7)] py-1 px-4 rounded-[3px] pointer-events-none">
            OFF
          </span>
        )}
      </span>
      <span className="truncate text-[10.5px] font-medium text-muted max-w-78 bg-[rgba(13,14,16,0.85)] px-4 rounded-[3px] group-[.is-selected]/thumb:text-[#ffe2ad] group-[.is-selected]/thumb:[background:none] group-[.is-compact]/zone:hidden">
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
