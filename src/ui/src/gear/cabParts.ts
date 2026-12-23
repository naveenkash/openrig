// A speaker, microphone or room dragged from a list onto the cab room, and how each one is fitted.
// The number is its place in the cab's own list of them.
import type { NodeInfo } from '../bridge/types';

export interface CabPiece {
  kind: 'speaker' | 'mic' | 'room';
  index: number;
}

// HTML drag data can't be read until the drop, so what is in flight is kept here.
let dragging: CabPiece | null = null;
export const partDrag = {
  start(e: React.DragEvent, kind: CabPiece['kind'], index: number) {
    dragging = { kind, index };
    e.dataTransfer.setData('text/plain', kind);
    e.dataTransfer.effectAllowed = 'copy';
    const picture = e.currentTarget.querySelector('svg');
    if (picture) e.dataTransfer.setDragImage(picture, picture.clientWidth / 2, picture.clientHeight / 2);
  },
  end() {
    dragging = null;
  },
  current: () => dragging,
};

type Write = (id: string, value: number) => void;
export const valueOf = (cab: NodeInfo, id: string) => cab.params.find((p) => p.id === id)?.value ?? 0;

export const roomIsOn = (cab: NodeInfo) => valueOf(cab, 'room.mute') < 0.5 && valueOf(cab, 'room.level') > -59.9;

// Putting a mic on a stand is asking to hear it, so it comes on.
export function fitMic(cab: NodeInfo, stand: number, model: number, write: Write) {
  write(`mic${stand}.model`, model);
  if (valueOf(cab, `mic${stand}.mute`) >= 0.5) write(`mic${stand}.mute`, 0);
}

// Choosing a room is asking to hear it: the room mics come on with it.
export function fitRoom(cab: NodeInfo, room: number, write: Write) {
  write('room.type', room);
  if (valueOf(cab, 'room.mute') >= 0.5) write('room.mute', 0);
  if (valueOf(cab, 'room.level') <= -59.9) write('room.level', -12);
}
