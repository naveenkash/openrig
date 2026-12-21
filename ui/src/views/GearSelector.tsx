// Gear Selector (the reference app's right-hand browser): tabs by category, gear
// grouped by type or by collection, favourites, search, collapsible groups
// (Cmd/Ctrl-click collapses or expands all). Click an item to swap the
// selected gear for it, or drag it onto the chain or the Gear View.
import { useMemo, useState } from 'react';
import type { Category, GearInfo } from '../bridge/types';
import { conesFor } from '../gear/looks';
import { MiniGear } from '../gear/Mini';
import { endDrag, startDrag, zoneAccepts } from '../state/dnd';
import { useRig } from '../state/rig';
import { useSetting } from '../state/settings';
import { CabParts, type CabPart } from './CabParts';
import { AmpIcon, PedalIcon, RackIcon, SpeakerIcon } from './icons';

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
      if (zone && zoneAccepts(zone.role, g.category)) {
        void rig.replaceGear(sel.id, g.type);
        return;
      }
    }
    if (sel.kind === 'zone') {
      const zone = rig.rig?.zones.find((z) => z.id === sel.zone);
      if (zone && zoneAccepts(zone.role, g.category)) {
        void rig.addGear(zone.id, g.type);
        return;
      }
    }
    // Otherwise put it in the first zone that takes it.
    const target = rig.rig?.zones.find((z) => zoneAccepts(z.role, g.category) && z.nodes.length < z.capacity);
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
    <aside className="selector" aria-label="Gear browser">
      <div className="selector__tabs" role="tablist">
        {tabs.map((t) => (
          <button
            key={t.id}
            type="button"
            role="tab"
            aria-selected={t.id === current.id}
            className={`selector__tab${t.id === current.id ? ' is-on' : ''}`}
            title={TAB_TIPS[t.id]}
            onClick={() => setTab(t.id)}
          >
            {t.id === 'stomps' ? <PedalIcon /> : t.id === 'amps' ? <AmpIcon /> : t.id === 'cabs' ? <SpeakerIcon /> : <RackIcon />}
            {t.label}
          </button>
        ))}
      </div>
      <div className="selector__tools">
        <input
          className="selector__search"
          type="search"
          placeholder="Search gear"
          aria-label="Search gear"
          value={query}
          onChange={(e) => setQuery(e.target.value)}
        />
        {current.id === 'cabs' && (
          <div className="seg selector__parts" role="radiogroup" aria-label="Cab section">
            {(['cabinets', 'speakers', 'mics', 'rooms'] as const).map((p) => (
              <button
                key={p}
                type="button"
                role="radio"
                aria-checked={cabPart === p}
                className={`seg__btn${cabPart === p ? ' is-on' : ''}`}
                title={PART_TIPS[p]}
                onClick={() => setCabPart(p)}
              >
                {p === 'cabinets' ? 'Cabs' : p === 'speakers' ? 'Speakers' : p === 'mics' ? 'Mics' : 'Rooms'}
              </button>
            ))}
          </div>
        )}
        <div className={`selector__filters${parts ? ' is-hidden' : ''}`}>
          <div className="seg" role="radiogroup" aria-label="Group by">
            {(['type', 'collection'] as const).map((s) => (
              <button
                key={s}
                type="button"
                role="radio"
                aria-checked={sortBy === s}
                className={`seg__btn${sortBy === s ? ' is-on' : ''}`}
                title={s === 'type' ? 'Group the list by kind of gear' : 'Group the list by collection'}
                onClick={() => setSortBy(s)}
              >
                {s === 'type' ? 'Type' : 'Collection'}
              </button>
            ))}
          </div>
          <button
            type="button"
            className={`star-filter${onlyFavorites ? ' is-on' : ''}`}
            aria-pressed={onlyFavorites}
            title={onlyFavorites ? 'Showing favourites only. Click to show everything' : 'Show only the gear you starred'}
            onClick={() => setOnlyFavorites(!onlyFavorites)}
          >
            <StarIcon filled={onlyFavorites} />
          </button>
        </div>
      </div>
      <div className="selector__list">
        {parts && <CabParts part={parts} query={query.trim()} />}
        {!parts && groups.length === 0 && (
          <div className="selector__empty">{onlyFavorites ? 'No favourites here yet. Star gear to pin it.' : 'Nothing matches.'}</div>
        )}
        {(parts ? [] : groups).map(([group, items]) => (
          <section key={group} className="selector__group">
            <button
              type="button"
              className="selector__group-title"
              aria-expanded={!collapsed.has(group)}
              title="Collapse or expand this group (⌘-click for every group)"
              onClick={(e) => toggleGroup(group, e.metaKey || e.ctrlKey)}
            >
              <span className={`selector__caret${collapsed.has(group) ? '' : ' is-open'}`} aria-hidden="true" />
              {group}
              <span className="selector__count">{items.length}</span>
            </button>
            {!collapsed.has(group) &&
              items.map((g) => (
                <div key={g.type} className="selector__row">
                  <button
                    type="button"
                    draggable
                    className="selector__item"
                    title={g.description}
                    onClick={() => choose(g)}
                    onDragStart={(e) => startDrag(e, { kind: 'gear', type: g.type, category: g.category })}
                    onDragEnd={() => endDrag()}
                  >
                    <span className="selector__thumb">
                      <MiniGear
                        type={g.type}
                        category={g.category}
                        knobs={g.params?.filter((p) => p.kind === 'continuous').length}
                        cones={g.category === 'cab' ? conesFor(g.traits) : undefined}
                      />
                    </span>
                    <span className="selector__text">
                      <span className="selector__name">{g.name}</span>
                      <span className="selector__desc">{g.description}</span>
                    </span>
                  </button>
                  <button
                    type="button"
                    className={`selector__fav${favorites.includes(g.type) ? ' is-on' : ''}`}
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
