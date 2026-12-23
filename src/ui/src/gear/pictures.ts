// Which pictures (public/art) a piece of gear is drawn with, beyond the parts the styles name.
import type { NodeInfo } from '../bridge/types';
import { roomIsOn, valueOf } from './cabParts';
import { conesFor } from './looks';
import { micLook } from './mics';

// What every rack and pedalboard is built with: a blank panel, a carrier and an empty bay.
export const sharedParts = ['plate', 'box', 'bay'];

export function picturesOf(node: NodeInfo): string[] {
  const names = [node.type, `${node.type}.small`];
  if (node.status.builtIn !== true) return names;
  const at = (id: string) => Math.round(valueOf(node, id));
  for (let cone = 1; cone <= conesFor(node.status); cone++) names.push(`speaker${at(`speaker${cone}`)}`);
  for (const mic of ['mic1.model', 'mic2.model']) names.push(`mic.${micLook(at(mic))}`);
  names.push('stand', 'clamp', 'weight', 'overheads');
  if (roomIsOn(node)) names.push(`room${at('room.type')}`);
  return [...new Set(names)];
}
