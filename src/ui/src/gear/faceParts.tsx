// What every faceplate is built from: the look as CSS variables, the screws
// and corners, a unit's name, and the actions its controls call.
import type { CSSProperties, MouseEvent } from 'react';
import type { NodeInfo, ParamInfo } from '../bridge/types';
import { useRig } from '../state/rig';
import type { Look } from './looks';

export function styleFor(look: Look): CSSProperties {
  return {
    '--body': look.body,
    '--ink': look.ink,
    '--accent': look.accent,
    '--piping': look.piping ?? '#cfcfcf',
    '--grille': look.grille ?? '#3a3a3a',
  } as CSSProperties;
}

export function useNodeActions(node: NodeInfo) {
  const rig = useRig();
  return {
    set: (p: ParamInfo) => (v: number) => rig.setParam(node.id, p.id, v),
    toggleBypass: () => rig.setBypass(node.id, !node.bypass),
  };
}

export function statusText(node: NodeInfo): string {
  const s = node.status;
  if (s.status === 'loading') return 'Loading…';
  if (s.status === 'failed') return (s.error as string) || 'Could not load the file';
  return '';
}

export const powerParam = (on: boolean, name = 'Power'): ParamInfo => ({
  id: 'power',
  name,
  min: 0,
  max: 1,
  default: 1,
  value: on ? 1 : 0,
  unit: '',
  kind: 'toggle',
  skew: 0,
});

export function Screws() {
  return (
    <>
      <span className="screw screw--tl" />
      <span className="screw screw--tr" />
      <span className="screw screw--bl" />
      <span className="screw screw--br" />
    </>
  );
}

export function Corners() {
  return (
    <>
      <span className="corner corner--tl" />
      <span className="corner corner--tr" />
      <span className="corner corner--bl" />
      <span className="corner corner--br" />
    </>
  );
}

export interface UnitProps {
  node: NodeInfo;
  selected?: boolean;
  onSelect?: () => void;
  // Opens the unit's menu (swap model, bypass, remove) from its name.
  onMenu?: (e: MouseEvent) => void;
}

export function UnitName({ node, onMenu, className }: { node: NodeInfo; onMenu?: (e: MouseEvent) => void; className: string }) {
  if (!onMenu) return <div className={className}>{node.name}</div>;
  return (
    <button type="button" className={`${className} unit-name`} aria-haspopup="menu" title="Change model, bypass or remove" onClick={onMenu}>
      {node.name}
      <span className="unit-name__caret" aria-hidden="true" />
    </button>
  );
}
