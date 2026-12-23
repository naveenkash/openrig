// Which pictures (public/art) a piece of gear is drawn with, beyond the parts the styles name.
import type { NodeInfo } from '../bridge/types';
import { roomIsOn } from './cabParts';
import { micLooks } from './mics';

export function picturesOf(node: NodeInfo): string[] {
  const names = [node.type, `${node.type}.small`];
  if (node.status.builtIn !== true) return names;
  const at = (id: string) => Math.round(node.params.find((p) => p.id === id)?.value ?? 0);
  for (let cone = 1; cone <= Number(node.status.cones ?? 4); cone++) names.push(`speaker${at(`speaker${cone}`)}`);
  for (const mic of ['mic1.model', 'mic2.model']) names.push(`mic.${micLooks[at(mic)] ?? 'dynamic'}`);
  names.push('stand', 'clamp', 'weight', 'overheads');
  if (roomIsOn(node)) names.push(`room${at('room.type')}`);
  return [...new Set(names)];
}
