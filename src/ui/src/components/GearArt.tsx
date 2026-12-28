// A rendered picture laid under a piece of gear's controls.
import { createContext, useContext } from 'react';
import { artUrl, overhang, type ArtShape } from './art';

// Set around gear drawn small (the chain, the browser): it uses the small pictures.
export const SmallArt = createContext(false);

// `over` is for a part of the picture laid on top of the controls: a lead hanging in front of the panel's print.
export function GearArt({ name, shape, over }: { name: string; shape: ArtShape; over?: boolean }) {
  const small = useContext(SmallArt);
  const [left, top, right, bottom] = overhang[shape];
  return (
    <img
      className={over ? 'gear-art gear-art--over' : 'gear-art'}
      src={artUrl(small ? `${name}.small` : name)}
      alt=""
      draggable={false}
      decoding="sync"
      style={{ left: -left, top: -top, width: `calc(100% + ${left + right}px)`, height: `calc(100% + ${top + bottom}px)` }}
    />
  );
}
