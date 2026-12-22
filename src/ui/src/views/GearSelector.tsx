// Gear Selector (the reference app's right-hand browser): tabs by category, gear
// grouped by type or by collection, favourites, search, collapsible groups
// (Cmd/Ctrl-click collapses or expands all). Click an item to swap the
// selected gear for it, or drag it onto the chain or the Gear View.
import {
  segBtnClass,
  segClass,
  selectorCaretClass,
  selectorDescClass,
  selectorItemClass,
  selectorNameClass,
  selectorRowClass,
  selectorSearchClass,
} from '../ui/classes';
import { useMemo, useState } from 'react';
import type { Category, GearInfo } from '../bridge/types';
import { freshNode, GearPicture } from '../gear/GearPicture';
import { zoneAccepts } from '../bridge/slots';
import { endDrag, startDrag } from '../state/dnd';
import { StillRig, useRig } from '../state/rig';
import { useSetting } from '../state/settings';
import { CabParts, type CabPart } from './CabParts';
import { AmpIcon, PedalIcon, RackIcon, SpeakerIcon } from '../components/icons';

const tabs: { id: string; label: string; categories: Category[] }[] = [
  { id: 'stomps', label: 'Stomps', categories: ['stomp'] },
  { id: 'amps', label: 'Amps', categories: ['amp', 'capture'] },
  { id: 'cabs', label: 'Cabs', categories: ['cab'] },
  { id: 'racks', label: 'Racks', categories: ['rack', 'utility'] },
];

// OpenRig's collections, in place of the reference app's product collections.
export function collectionOf(g: GearInfo): string {
  if (g.type === 'nam' || g.type === 'ircab') return 'Captures & IRs';
  return 'OpenRig Core';
}

const TAB_TIPS: Record<string, string> = {
  stomps: 'Stomps: pedals for before the amp or in its effects loop',
  amps: 'Amps: built-in amplifiers and the capture player',
  cabs: 'Cabs: cabinets, speakers, microphones and rooms',
  racks: 'Racks: studio effects for after the cabinet',
};
const PART_TIPS: Record<string, string> = {
  cabinets: 'Whole cabinets, to replace the one loaded',
  speakers: 'Speakers, to fit in the cones of the loaded cabinet',
  mics: 'Microphones for the two mic stands',
  rooms: 'Rooms the cabinet can stand in',
};

export function GearSelector() {
  const rig = useRig();
  const [tab, setTab] = useSetting('browser.tab', 'stomps');
  const [sortBy, setSortBy] = useSetting<'type' | 'collection'>('browser.sortBy', 'type');
  const [favorites, setFavorites] = useSetting<string[]>('browser.favorites', []);
  const [onlyFavorites, setOnlyFavorites] = useState(false);
  const [query, setQuery] = useState('');
  const [collapsed, setCollapsed] = useState<Set<string>>(new Set());
  const [cabPart, setCabPart] = useSetting<'cabinets' | CabPart>('browser.cabPart', 'cabinets');

  const current = tabs.find((t) => t.id === tab) ?? tabs[0]!;
  // The cab tab also lists the parts of a cab room.
  const parts = current.id === 'cabs' && cabPart !== 'cabinets' ? cabPart : null;
  const groups = useMemo(() => {
    const q = query.trim().toLowerCase();
    const map = new Map<string, GearInfo[]>();
    for (const g of rig.gear) {
      if (!current.categories.includes(g.category)) continue;
      if (onlyFavorites && !favorites.includes(g.type)) continue;
      if (q && !`${g.name} ${g.group} ${g.description}`.toLowerCase().includes(q)) continue;
      const key = sortBy === 'collection' ? collectionOf(g) : g.group;
      map.set(key, [...(map.get(key) ?? []), g]);
    }
    return [...map.entries()];
  }, [rig.gear, current, query, sortBy, onlyFavorites, favorites]);

  const choose = (g: GearInfo) => {
    const sel = rig.selection;
    if (sel.kind === 'node') {
      const zone = rig.rig?.zones.find((z) => z.nodes.includes(sel.id));
      if (zone && zoneAccepts(zone, g.category)) {
        void rig.replaceGear(sel.id, g.type);
        return;
      }
    }
    if (sel.kind === 'zone') {
      const zone = rig.rig?.zones.find((z) => z.id === sel.zone);
      if (zone && zoneAccepts(zone, g.category)) {
        void rig.addGear(zone.id, g.type);
        return;
      }
    }
    // Otherwise put it in the first zone that takes it.
    const target = rig.rig?.zones.find((z) => zoneAccepts(z, g.category) && z.nodes.length < z.capacity);
    // A cab swaps the one that's there; the second cab is added from the
    // chain's + slot.
    if (target?.role === 'cab' && target.nodes[0] !== undefined) void rig.replaceGear(target.nodes[0], g.type);
    else if (target) void rig.addGear(target.id, g.type);
  };

  const toggleGroup = (group: string, all: boolean) => {
    setCollapsed((prev) => {
      if (all) return prev.size > 0 ? new Set() : new Set(groups.map(([g]) => g));
      const next = new Set(prev);
      if (next.has(group)) next.delete(group);
      else next.add(group);
      return next;
    });
  };

  const toggleFavorite = (type: string) => setFavorites(favorites.includes(type) ? favorites.filter((t) => t !== type) : [...favorites, type]);

  return (
    <aside
      className="[grid-column:2] [grid-row:2_/_4] flex flex-col min-h-0 [border-left:1px_solid_#000] [background:linear-gradient(90deg,#121316,#16171b)] [box-shadow:inset_1px_0_0_rgba(255,255,255,0.04)]"
      aria-label="Gear browser"
    >
      <div
        className="[background-color:var(--frame-1)] [background-image:linear-gradient(rgba(255,255,255,0.035),rgba(0,0,0,0.18))] grid grid-cols-[repeat(4,1fr)] gap-3 p-6 [border-bottom:1px_solid_#000] [box-shadow:var(--bevel)]"
        role="tablist"
      >
        {tabs.map((t) => (
          <button
            key={t.id}
            type="button"
            role="tab"
            aria-selected={t.id === current.id}
            className={`[background:none] border-0 rounded-[5px] py-6 px-0 cursor-pointer text-muted font-display font-bold text-[13.5px] tracking-[0.06em] uppercase [transition:color_0.15s,background-color_0.15s] flex flex-col items-center gap-3 [&&]:px-0 [&&]:pt-6 [&&]:pb-5 [&_svg]:size-16 [&_svg]:opacity-80 [&.is-on]:[&_svg]:opacity-100 hover:text-ink [&.is-on]:text-[#1c1503] [&.is-on]:[background:linear-gradient(#f7d27a,#dca52b)] [&.is-on]:[box-shadow:inset_0_1px_0_rgba(255,255,255,0.45),0_1px_3px_rgba(0,0,0,0.6)] ${t.id === current.id ? 'is-on' : ''}`}
            title={TAB_TIPS[t.id]}
            onClick={() => setTab(t.id)}
          >
            {t.id === 'stomps' ? <PedalIcon /> : t.id === 'amps' ? <AmpIcon /> : t.id === 'cabs' ? <SpeakerIcon /> : <RackIcon />}
            {t.label}
          </button>
        ))}
      </div>
      <div className="p-8 flex flex-col gap-7 [border-bottom:1px_solid_#000] [box-shadow:0_1px_0_var(--line-soft)]">
        <input
          className={selectorSearchClass}
          type="search"
          placeholder="Search gear"
          aria-label="Search gear"
          value={query}
          onChange={(e) => setQuery(e.target.value)}
        />
        {current.id === 'cabs' && (
          <div className={`${segClass} selectorParts [&&&]:flex-none`} role="radiogroup" aria-label="Cab section">
            {(['cabinets', 'speakers', 'mics', 'rooms'] as const).map((p) => (
              <button
                key={p}
                type="button"
                role="radio"
                aria-checked={cabPart === p}
                className={`${segBtnClass} ${cabPart === p ? 'is-on' : ''}`}
                title={PART_TIPS[p]}
                onClick={() => setCabPart(p)}
              >
                {p === 'cabinets' ? 'Cabs' : p === 'speakers' ? 'Speakers' : p === 'mics' ? 'Mics' : 'Rooms'}
              </button>
            ))}
          </div>
        )}
        <div className={`flex gap-6 items-center [&.is-hidden]:hidden ${parts ? 'is-hidden' : ''}`}>
          <div className={segClass} role="radiogroup" aria-label="Group by">
            {(['type', 'collection'] as const).map((s) => (
              <button
                key={s}
                type="button"
                role="radio"
                aria-checked={sortBy === s}
                className={`${segBtnClass} ${sortBy === s ? 'is-on' : ''}`}
                title={s === 'type' ? 'Group the list by kind of gear' : 'Group the list by collection'}
                onClick={() => setSortBy(s)}
              >
                {s === 'type' ? 'Type' : 'Collection'}
              </button>
            ))}
          </div>
          <button
            type="button"
            className={`w-30 h-28 rounded-[6px] border-0 cursor-pointer grid place-items-center text-muted [background:var(--well)] [box-shadow:var(--recess)] [&.is-on]:text-path ${onlyFavorites ? 'is-on' : ''}`}
            aria-pressed={onlyFavorites}
            title={onlyFavorites ? 'Showing favourites only. Click to show everything' : 'Show only the gear you starred'}
            onClick={() => setOnlyFavorites(!onlyFavorites)}
          >
            <StarIcon filled={onlyFavorites} />
          </button>
        </div>
      </div>
      <div className="overflow-y-auto flex-1 px-0 pt-4 pb-14">
        {parts && <CabParts part={parts} query={query.trim()} />}
        {!parts && groups.length === 0 && (
          <div className="text-muted p-18 text-center text-pretty">{onlyFavorites ? 'No favourites here yet. Star gear to pin it.' : 'Nothing matches.'}</div>
        )}
        {(parts ? [] : groups).map(([group, items]) => (
          <section key={group} className="selector__group">
            <button
              type="button"
              className="flex items-center gap-7 w-full [background:none] border-0 px-12 pt-9 pb-6 cursor-pointer font-display text-[12.5px] font-bold tracking-[0.14em] uppercase text-muted hover:text-ink"
              aria-expanded={!collapsed.has(group)}
              title="Collapse or expand this group (⌘-click for every group)"
              onClick={(e) => toggleGroup(group, e.metaKey || e.ctrlKey)}
            >
              <span className={`${selectorCaretClass} ${collapsed.has(group) ? '' : 'is-open'}`} aria-hidden="true" />
              {group}
              <span className="ml-auto [font-family:Inter,sans-serif] text-[10.5px] font-semibold tracking-[0] text-faint tabular-nums">{items.length}</span>
            </button>
            {!collapsed.has(group) &&
              items.map((g) => (
                <div key={g.type} className={selectorRowClass}>
                  <div
                    role="button"
                    tabIndex={0}
                    draggable
                    className={selectorItemClass}
                    title={g.description}
                    onClick={() => choose(g)}
                    onKeyDown={(e) => (e.key === 'Enter' || e.key === ' ') && choose(g)}
                    onDragStart={(e) => startDrag(e, { kind: 'gear', type: g.type, category: g.category })}
                    onDragEnd={() => endDrag()}
                  >
                    <span className="w-62 h-50 flex-none grid place-items-center">
                      <StillRig>
                        <GearPicture node={freshNode(g)} width={62} height={50} />
                      </StillRig>
                    </span>
                    <span className="flex flex-col min-w-0 gap-1">
                      <span className={selectorNameClass}>{g.name}</span>
                      <span className={selectorDescClass}>{g.description}</span>
                    </span>
                  </div>
                  <button
                    type="button"
                    className={`size-26 flex-none mr-4 border-0 rounded-[5px] [background:none] cursor-pointer text-faint grid place-items-center opacity-0 [transition:opacity_0.12s,color_0.12s] [&&&]:group-hover/selectorRow:opacity-100 [&&]:focus-visible:opacity-100 [&.is-on]:opacity-100 hover:text-ink [&.is-on]:text-path ${favorites.includes(g.type) ? 'is-on' : ''}`}
                    aria-pressed={favorites.includes(g.type)}
                    aria-label={`${favorites.includes(g.type) ? 'Unstar' : 'Star'} ${g.name}`}
                    title={favorites.includes(g.type) ? 'Remove from favourites' : 'Add to favourites'}
                    onClick={() => toggleFavorite(g.type)}
                  >
                    <StarIcon filled={favorites.includes(g.type)} />
                  </button>
                </div>
              ))}
          </section>
        ))}
      </div>
    </aside>
  );
}

function StarIcon({ filled }: { filled: boolean }) {
  return (
    <svg viewBox="0 0 24 24" width="14" height="14" aria-hidden="true">
      <path
        d="M12 3.5l2.6 5.3 5.9.9-4.3 4.1 1 5.8L12 16.9l-5.2 2.7 1-5.8L3.5 9.7l5.9-.9z"
        fill={filled ? 'currentColor' : 'none'}
        stroke="currentColor"
        strokeWidth="1.5"
        strokeLinejoin="round"
      />
    </svg>
  );
}
