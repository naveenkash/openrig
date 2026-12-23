// The bar under the Gear View: what is shown, its model menu and presets.
import { btnClass, iconBtnClass } from '../ui/classes';
import { ChevronIcon, LinkIcon, PowerIcon, ResetIcon, SlidersIcon } from '../components/icons';
import { useState } from 'react';
import type { GearInfo, NodeInfo, ZoneInfo } from '../bridge/types';
import { zoneAccepts } from '../bridge/slots';
import { modelMenuItems, useModelClipboard } from '../components/ModelMenu';
import { ContextMenu } from '../components/ContextMenu';
import { useSetting } from '../state/settings';
import { useRig } from '../state/rig';
import { Dropdown } from '../components/Dropdown';

// Model menu with previous/next arrows, as on the reference app's gear views.
export function GearHeader({ title }: { title: string }) {
  const rig = useRig();
  const sel = rig.selection;
  const [cabLink, setCabLink] = useSetting('cabLink', true);
  const [cabBypass] = useSetting('cabBypass', false);
  const node = sel.kind === 'node' ? rig.node(sel.id) : undefined;
  const zone = node ? rig.rig?.zones.find((z) => z.nodes.includes(node.id)) : undefined;
  const options = node && zone ? rig.gear.filter((g) => zoneAccepts(zone, g.category) && sameFamily(g, node)) : [];
  const index = options.findIndex((g) => g.type === node?.type);
  const basedOn = rig.gear.find((g) => g.type === node?.type)?.basedOn;
  const step = (d: number) => {
    if (!node || options.length < 2) return;
    const next = options[(index + d + options.length) % options.length]!;
    void rig.replaceGear(node.id, next.type);
  };
  const manyUnits = zone && (zone.role === 'stomps' || zone.role === 'inserts') && zone.nodes.length > 1;
  return (
    <div className="gear-header [background-color:var(--frame-1)] [background-image:linear-gradient(rgba(255,255,255,0.035),rgba(0,0,0,0.18))]">
      <div className="flex items-center gap-10 min-w-0">
        {manyUnits && <BypassAll zone={zone} />}
        {basedOn && (
          <span className="ml-auto min-w-0 line-clamp-2 text-right text-[12px] leading-[14px] text-muted" title={`Based on: ${basedOn}`}>
            Based on {basedOn}
          </span>
        )}
      </div>
      <div className="flex items-center gap-6">
        {node && (
          <button
            type="button"
            className={`${iconBtnClass} [&.is-on]:text-path [&.is-on]:[filter:drop-shadow(0_0_4px_rgba(246,166,35,0.6))] ${node.bypass ? '' : 'is-on'}`}
            aria-pressed={!node.bypass}
            aria-label={`${node.name} on/off`}
            title={node.bypass ? 'Bypassed: the signal passes through untouched. Click to switch it on' : 'On. Click to bypass this unit'}
            onClick={() => rig.setBypass(node.id, !node.bypass)}
          >
            <PowerIcon />
          </button>
        )}
        {node && options.length > 1 ? (
          <>
            <button type="button" className={iconBtnClass} aria-label="Previous model" title="Previous model in this slot" onClick={() => step(-1)}>
              <ChevronIcon dir="left" />
            </button>
            <Dropdown
              className="gear-header__select gearHeaderSelect"
              aria-label="Model"
              value={node.type}
              onChange={(e) => void rig.replaceGear(node.id, e.target.value)}
            >
              {groupBy(options).map(([group, items]) => (
                <optgroup key={group} label={group}>
                  {items.map((g) => (
                    <option key={g.type} value={g.type}>
                      {g.name}
                    </option>
                  ))}
                </optgroup>
              ))}
            </Dropdown>
            <button type="button" className={iconBtnClass} aria-label="Next model" title="Next model in this slot" onClick={() => step(1)}>
              <ChevronIcon dir="right" />
            </button>
          </>
        ) : (
          <div className="gear-header__title">{title}</div>
        )}
        {(node?.category === 'amp' || node?.category === 'cab') && (
          <button
            type="button"
            className={`${iconBtnClass} [&.is-on]:text-path [&.is-on]:[background:rgba(246,166,35,0.12)] ${cabLink ? 'is-on' : ''}`}
            aria-pressed={cabLink}
            aria-label="Cab link"
            title={`Cab link is ${cabLink ? 'on' : 'off'}: when on, changing the amp also loads its matching cabinet`}
            onClick={() => setCabLink(!cabLink)}
          >
            <LinkIcon />
          </button>
        )}
      </div>
      {node && (
        <div className="flex items-center justify-end gap-6">
          {node.category === 'cab' && cabBypass && (
            <span className="self-center text-[11.5px] font-semibold text-[#f7d27a] whitespace-nowrap" title="Preferences › Bypass all cabs is on">
              All cabs bypassed
            </span>
          )}
          <HeaderMenu node={node} />
          <button
            type="button"
            className={`${btnClass} is-small is-icon`}
            title="Reset: put every control on this unit back to its default"
            onClick={() => rig.resetNode(node.id)}
          >
            <ResetIcon />
            Reset
          </button>
        </div>
      )}
    </div>
  );
}

// Copy, paste and presets for the selected model.
function HeaderMenu({ node }: { node: NodeInfo }) {
  const clipboardType = useModelClipboard();
  const [menu, setMenu] = useState<{ x: number; y: number } | null>(null);
  return (
    <>
      <button
        type="button"
        className={`${btnClass} is-small is-icon`}
        aria-haspopup="menu"
        aria-label={`${node.name} settings menu`}
        title="Copy, paste and presets for this model"
        onClick={(e) => {
          const r = e.currentTarget.getBoundingClientRect();
          setMenu({ x: r.left, y: r.bottom + 4 });
        }}
      >
        <SlidersIcon />
        Settings ▾
      </button>
      {menu && <ContextMenu x={menu.x} y={menu.y} items={modelMenuItems(node, clipboardType)} onClose={() => setMenu(null)} />}
    </>
  );
}

// Stomp View: switch every unit in the zone off, or back on.
function BypassAll({ zone }: { zone: ZoneInfo }) {
  const rig = useRig();
  const units = zone.nodes.map((id) => rig.node(id)).filter((n): n is NodeInfo => !!n);
  const anyOn = units.some((n) => !n.bypass);
  return (
    <button
      type="button"
      className={`${btnClass} is-small is-icon`}
      title={anyOn ? 'Bypass every unit in this section' : 'Switch every unit in this section on'}
      onClick={() => units.forEach((n) => rig.setBypass(n.id, anyOn))}
    >
      <PowerIcon />
      {anyOn ? 'Bypass all' : 'All on'}
    </button>
  );
}

export function sameFamily(g: GearInfo, node: NodeInfo) {
  // Amps swap with amps, stomps with stomps, racks with racks.
  if (node.category === 'capture' || node.category === 'amp') return g.category === 'amp' || g.category === 'capture';
  return g.category === node.category;
}

function groupBy(items: GearInfo[]): [string, GearInfo[]][] {
  const map = new Map<string, GearInfo[]>();
  for (const g of items) map.set(g.group, [...(map.get(g.group) ?? []), g]);
  return [...map.entries()];
}
