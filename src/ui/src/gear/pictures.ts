// Which pictures (public/art) a piece of gear is drawn with, beyond the parts the styles name.
import type { NodeInfo } from '../bridge/types';
import { roomIsOn, valueOf } from './cabParts';
import { conesFor, lookFor } from './looks';
import { micLook } from './mics';

// What every rack and pedalboard is built with: a blank panel, a carrier and an empty bay.
export const sharedParts = ['plate', 'box', 'bay'];

// The selector for the socket an amp's lead is in, if it can be moved.
export const socketOf = (node: NodeInfo) => node.params.find((p) => p.id === 'input' && p.kind === 'choice');

// An amp whose lead can be moved has a picture for each socket; the plain one has it where the amp starts.
export function ampPicture(node: NodeInfo): string {
  const input = socketOf(node);
  return input && input.value !== input.default ? `${node.type}.in${input.value}` : node.type;
}

export function picturesOf(node: NodeInfo): string[] {
  const names = [node.type, `${node.type}.small`];
  if (lookFor(node.type, node.category).shape === 'amp') {
    // Its lead is a picture of its own, laid over the panel's print; there is a pair for each socket it can go in.
    const plugs = socketOf(node)?.choices?.length ?? 1;
    for (let plug = 0; plug < plugs; plug++) {
      const name = ampPicture({ ...node, params: node.params.map((p) => (p.id === 'input' ? { ...p, value: plug } : p)) });
      names.push(name, `${name}.lead`, `${name}.lead.small`);
    }
  }
  if (node.status.builtIn !== true) return names;
  const at = (id: string) => Math.round(valueOf(node, id));
  for (let cone = 1; cone <= conesFor(node.status); cone++) names.push(`speaker${at(`speaker${cone}`)}`);
  for (const mic of ['mic1.model', 'mic2.model']) names.push(`mic.${micLook(at(mic))}`);
  names.push('stand', 'clamp', 'weight', 'overheads');
  if (roomIsOn(node)) names.push(`room${at('room.type')}`);
  return [...new Set(names)];
}
