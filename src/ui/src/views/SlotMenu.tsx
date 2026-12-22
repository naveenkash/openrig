// The menu of a rack slot (the reference app's slot menu): every model the slot
// can hold, by kind or by collection, each kind opening a list beside it.
// The model in the slot is marked; Empty takes it out.
import { aboutGear } from '../gear/about';
import { menuClass, menuItemClass, slotMenuRuleClass } from '../ui/classes';
import { useEffect, useLayoutEffect, useMemo, useRef, useState } from 'react';
import { createPortal } from 'react-dom';
import type { GearInfo, NodeInfo, ZoneInfo } from '../bridge/types';
import { zoneAccepts } from '../bridge/slots';
import { useRig } from '../state/rig';
import { useSetting } from '../state/settings';
import { collectionOf } from './GearSelector';

interface Group {
  label: string;
  items: GearInfo[];
}

interface SlotMenuProps {
  x: number;
  y: number;
  zone: ZoneInfo;
  node?: NodeInfo; // the unit to change; without one, the pick is added
  index?: number; // where to add it: at the end if not said
  onClose: () => void;
}

export function SlotMenu({ x, y, zone, node, index, onClose }: SlotMenuProps) {
  const rig = useRig();
  const [sortBy, setSortBy] = useSetting<'type' | 'collection'>('browser.sortBy', 'type');
  const [open, setOpen] = useState<{ label: string; top: number } | null>(null);
  const ref = useRef<HTMLDivElement>(null);
  const [place, setPlace] = useState({ left: x, top: y, flip: false });

  // What the section is for, by kind (or collection), then the rest in one list of its own: pedals in a rack, rack units on a pedalboard.
  const groups = useMemo(() => {
    const fits = rig.gear.filter((g) => zoneAccepts(zone, g.category)).sort((a, b) => a.name.localeCompare(b.name));
    const guest = (g: GearInfo) => (g.category === 'stomp') !== (zone.role === 'stomps');
    const byKey = new Map<string, GearInfo[]>();
    for (const g of fits.filter((g) => !guest(g))) {
      const key = sortBy === 'collection' ? collectionOf(g) : g.group;
      byKey.set(key, [...(byKey.get(key) ?? []), g]);
    }
    const main: Group[] = [...byKey.entries()].map(([label, items]) => ({ label, items }));
    main.sort((a, b) => a.label.localeCompare(b.label));
    const guests = fits.filter(guest);
    return { main, guests: guests.length ? [{ label: zone.role === 'stomps' ? 'Racks' : 'Stomps', items: guests }] : [] };
  }, [rig.gear, zone, sortBy]);

  useEffect(() => {
    const close = (e: Event) => {
      if (!ref.current?.contains(e.target as Node)) onClose();
    };
    const onKey = (e: KeyboardEvent) => e.key === 'Escape' && onClose();
    window.addEventListener('pointerdown', close, true);
    window.addEventListener('keydown', onKey);
    return () => {
      window.removeEventListener('pointerdown', close, true);
      window.removeEventListener('keydown', onKey);
    };
  }, [onClose]);

  // Keep it on screen: up from the click if there is no room below, lists to the left if none to the right.
  useLayoutEffect(() => {
    const el = ref.current?.querySelector<HTMLElement>('.slot-menu__main');
    if (!el) return;
    const r = el.getBoundingClientRect();
    const left = Math.max(6, Math.min(x, window.innerWidth - r.width - 6));
    const top = Math.max(6, Math.min(y, window.innerHeight - r.height - 6));
    setPlace({ left, top, flip: left + r.width + 250 > window.innerWidth });
  }, [x, y, groups]);

  const pick = (g: GearInfo) => {
    if (node) {
      if (g.type !== node.type) void rig.replaceGear(node.id, g.type);
    } else void rig.addGear(zone.id, g.type, index);
    onClose();
  };
  const holds = (group: Group) => !!node && group.items.some((g) => g.type === node.type);
  const row = (group: Group) => (
    <button
      key={group.label}
      type="button"
      role="menuitem"
      aria-haspopup="menu"
      aria-expanded={open?.label === group.label}
      className={`${menuItemClass} flex! items-center gap-0 [&>span]:mr-auto [&>span]:pr-18 [&&]:[&.is-open]:[&:not(:hover)]:[&:not(:focus-visible)]:[background:rgba(255,255,255,0.08)] ${holds(group) ? 'is-current' : ''} ${open?.label === group.label ? 'is-open' : ''}`}
      onPointerEnter={(e) => setOpen({ label: group.label, top: e.currentTarget.offsetTop })}
      onFocus={(e) => setOpen({ label: group.label, top: e.currentTarget.offsetTop })}
      onClick={(e) => setOpen({ label: group.label, top: e.currentTarget.offsetTop })}
    >
      <span>{group.label}</span>
      <svg viewBox="0 0 8 12" width="7" height="11" aria-hidden="true">
        <path d="M1.5 1.5 6 6l-4.5 4.5" fill="none" stroke="currentColor" strokeWidth="1.6" strokeLinecap="round" strokeLinejoin="round" />
      </svg>
    </button>
  );
  const shown = [...groups.main, ...groups.guests].find((g) => g.label === open?.label);

  return createPortal(
    <div className={`slotMenu group/slotMenu fixed z-100 ${place.flip ? 'is-flip' : ''}`} ref={ref} style={{ left: place.left, top: place.top }}>
      <div className={`menu ${menuClass} slot-menu__main slotMenuMain min-w-200`} role="menu" aria-label={`Models for ${zone.label}`}>
        {(['type', 'collection'] as const).map((s) => (
          <button
            key={s}
            type="button"
            role="menuitemradio"
            aria-checked={sortBy === s}
            className={`${menuItemClass} ${sortBy === s ? 'is-current' : ''}`}
            onPointerEnter={() => setOpen(null)}
            onClick={() => setSortBy(s)}
          >
            {s === 'type' ? 'Type' : 'Collection'}
          </button>
        ))}
        <div className={slotMenuRuleClass} />
        {node && (
          <button
            type="button"
            role="menuitem"
            className={menuItemClass}
            onPointerEnter={() => setOpen(null)}
            onClick={() => {
              void rig.removeGear(node.id);
              onClose();
            }}
          >
            Empty
          </button>
        )}
        {groups.main.map(row)}
        {groups.guests.length > 0 && <div className={slotMenuRuleClass} />}
        {groups.guests.map(row)}
      </div>
      {shown && open && (
        <div
          className={`menu ${menuClass} slotMenuList [&&]:in-[.slotMenu]:absolute in-[.slotMenu]:left-[calc(100%_+_3px)] in-[.slotMenu]:min-w-210 in-[.slotMenu]:max-h-[70vh] in-[.slotMenu]:overflow-y-auto group-[.is-flip]/slotMenu:left-auto group-[.is-flip]/slotMenu:right-[calc(100%_+_3px)]`}
          role="menu"
          aria-label={shown.label}
          style={{ top: open.top }}
          ref={(el) => {
            if (el) keepOnScreen(el);
          }}
        >
          {shown.items.map((g) => (
            <button
              key={g.type}
              type="button"
              role="menuitem"
              title={aboutGear(g)}
              className={`${menuItemClass} ${node?.type === g.type ? 'is-current' : ''}`}
              onClick={() => pick(g)}
            >
              {g.name}
            </button>
          ))}
        </div>
      )}
    </div>,
    document.body,
  );
}

// A long list opened near the bottom of the window moves up to fit.
function keepOnScreen(el: HTMLElement) {
  el.style.marginTop = '0px';
  const over = el.getBoundingClientRect().bottom - (window.innerHeight - 6);
  if (over > 0) el.style.marginTop = `${-over}px`;
}
