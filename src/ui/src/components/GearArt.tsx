// A rendered picture laid under a piece of gear's controls.
import { createContext, useContext } from 'react';
import { artUrl, overhang, type ArtShape } from './art';

// Set around gear drawn small (the chain, the browser): it uses the small pictures.
export const SmallArt = createContext(false);

export function GearArt({ name, shape }: { name: string; shape: ArtShape }) {
  const small = useContext(SmallArt);
  const [left, top, right, bottom] = overhang[shape];
  return (
    <img
      className="gear-art"
      src={artUrl(small ? `${name}.small` : name)}
      alt=""
      draggable={false}
      decoding="async"
      style={{ left: -left, top: -top, width: `calc(100% + ${left + right}px)`, height: `calc(100% + ${top + bottom}px)` }}
    />
  );
}
