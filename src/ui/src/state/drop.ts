// Where gear being dragged lands in a row of units: on one, to take its place, or between two.
import type { ZoneInfo } from '../bridge/types';
import { zoneAccepts } from '../bridge/slots';
import type { DragItem } from './dnd';
import type { RigApi } from './rig';

export type Drop = { on: 'unit' | 'gap'; index: number };

interface Span {
  left: number;
  right: number;
}

export interface Landing {
  insert: boolean;
  replace: boolean;
}

// What a section allows of the thing in hand. New gear can take a unit's place; a unit already in the rig only moves.
export function landing(zone: ZoneInfo, item: DragItem | null): Landing {
  if (!item || !zoneAccepts(zone, item.category)) return { insert: false, replace: false };
  const full = zone.nodes.length >= zone.capacity;
  if (item.kind === 'node') return { insert: !full || item.fromZone === zone.id, replace: false };
  return { insert: !full, replace: zone.nodes.length > 0 };
}

// The middle half of a unit replaces it and the rest of the row goes between. With no room to insert, the nearest unit is it.
export function dropAt(units: Span[], x: number, can: Landing): Drop | null {
  const middle = (s: Span) => (s.left + s.right) / 2;
  if (can.replace) {
    const near = units.reduce((best, s, i) => (Math.abs(x - middle(s)) < Math.abs(x - middle(units[best]!)) ? i : best), 0);
    const unit = units[near];
    if (unit && (!can.insert || Math.abs(x - middle(unit)) <= (unit.right - unit.left) / 4)) return { on: 'unit', index: near };
  }
  if (!can.insert) return null;
  const after = units.findIndex((s) => x < middle(s));
  return { on: 'gap', index: after < 0 ? units.length : after };
}

export function dropInto(rig: RigApi, zone: ZoneInfo, item: DragItem, drop: Drop) {
  if (item.kind === 'node') return void rig.moveGear(item.id, zone.id, drop.index);
  if (drop.on === 'gap') return void rig.addGear(zone.id, item.type, drop.index);
  const unit = zone.nodes[drop.index];
  if (unit !== undefined && rig.node(unit)?.type !== item.type) void rig.replaceGear(unit, item.type);
}
