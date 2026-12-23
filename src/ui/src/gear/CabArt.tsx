// Small pictures for the cab room's choices: each speaker from the front, each
// room as the cab stands in it. Numbered as the engine lists them (CabParts.cpp).
import { artUrl } from '../components/art';

export function SpeakerArt({ index }: { index: number }) {
  return <img className="speaker-art" src={artUrl(`speaker${index}`)} alt="" draggable={false} decoding="async" />;
}

export function RoomArt({ index }: { index: number }) {
  return <img className="room-art" src={artUrl(`room${index}.small`)} alt="" draggable={false} decoding="async" />;
}
