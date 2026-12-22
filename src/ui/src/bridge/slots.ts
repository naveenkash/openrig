// Which gear a zone takes. The engine decides (src/gear/Slots.cpp); this reads
// the table it wrote.
import rules from './generated/rig.json';
import type { Category } from './types';

const slots: Record<string, Record<string, string[]>> = rules.slots;

export function zoneAccepts(zone: { role: string; stage: string }, category: Category): boolean {
  return !!slots[zone.role]?.[zone.stage]?.includes(category);
}
