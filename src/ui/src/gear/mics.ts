// The cab room's microphones as pictures (tools/gearart/mics.py): how wide each
// is where its clip holds it, and how far below the capsule its body ends.
// In the order the engine lists its mic models (CabParts.cpp).
export const micBodies = {
  dynamic: { clipWidth: 20, tail: 100 },
  condenser: { clipWidth: 38, tail: 104 },
  ribbon: { clipWidth: 14, tail: 100 },
  broad: { clipWidth: 34, tail: 96 },
  pencil: { clipWidth: 16, tail: 108 },
  vintage: { clipWidth: 14, tail: 100 },
  side: { clipWidth: 22, tail: 96 },
  kick: { clipWidth: 20, tail: 100 },
  broadcast: { clipWidth: 30, tail: 98 },
  warm: { clipWidth: 40, tail: 104 },
  tube: { clipWidth: 36, tail: 104 },
  activeRibbon: { clipWidth: 26, tail: 96 },
  bullet: { clipWidth: 16, tail: 98 },
  wand: { clipWidth: 16, tail: 104 },
};

export type MicLook = keyof typeof micBodies;

export const micLooks = Object.keys(micBodies) as MicLook[];
export const micLook = (index: number): MicLook => micLooks[index] ?? 'dynamic';
