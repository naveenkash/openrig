// Gear Selector (the reference app's right-hand browser): tabs by category, gear
// grouped by type or by collection, favourites, search, collapsible groups
// (Cmd/Ctrl-click collapses or expands all). With the same kind of gear on show, a
// click swaps it; otherwise drag it onto the chain or the Gear View, or double-click.
import { iconBtnClass, segBtnClass, segClass, selectorCaretClass, selectorSearchClass } from '../ui/classes';
import { useMemo, useState } from 'react';
import type { Category, GearInfo } from '../bridge/types';
import { matchesSearch } from '../gear/about';
import { zoneAccepts } from '../bridge/slots';
import { useRig } from '../state/rig';
import { useSetting } from '../state/settings';
import { CabParts, type CabPart } from './CabParts';
import { GearTile } from './GearTile';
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
  const [hint, setHint] = useState<GearInfo | null>(null);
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
      if (q && !matchesSearch(g, q)) continue;
      const key = sortBy === 'collection' ? collectionOf(g) : g.group;
      map.set(key, [...(map.get(key) ?? []), g]);
    }
    return [...map.entries()];
  }, [rig.gear, current, query, sortBy, onlyFavorites, favorites]);

  const selected = rig.selection.kind === 'node' ? rig.node(rig.selection.id) : undefined;
  const zones = rig.rig?.zones ?? [];
  // The section on show, if gear picked here goes straight into it: one with this kind of gear in it, or an empty one that takes it.
  const target = (g: GearInfo) => {
    const sel = rig.selection;
    if (selected && current.categories.includes(selected.category)) return zones.find((z) => z.nodes.includes(selected.id) && zoneAccepts(z, g.category));
    return sel.kind === 'zone' ? zones.find((z) => z.id === sel.zone && zoneAccepts(z, g.category) && z.nodes.length < z.capacity) : undefined;
  };
  // True once it has gone in. Anything else has to be put somewhere by hand.
  const choose = (g: GearInfo) => {
    const zone = target(g);
    setHint(zone ? null : g);
    if (!zone) return false;
    if (!selected) void rig.addGear(zone.id, g.type);
    else if (selected.type !== g.type) void rig.replaceGear(selected.id, g.type);
    return true;
  };
  // The first section with room for it; an amp or a cab takes the place of the first one there is.
  const addAnywhere = (g: GearInfo) => {
    setHint(null);
    const homes = zones.filter((z) => zoneAccepts(z, g.category));
    const swap = homes.find((z) => z.role === 'amp' || z.role === 'cab')?.nodes[0];
    const room = homes.find((z) => z.nodes.length < z.capacity);
    if (swap !== undefined) void rig.replaceGear(swap, g.type);
    else if (room) void rig.addGear(room.id, g.type);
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
      <SearchBox value={query} onChange={setQuery} />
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
      <div className="overflow-y-auto flex-1 min-h-0 pb-14">
        {parts && <CabParts part={parts} query={query.trim()} />}
        {!parts && groups.length === 0 && (
          <div className="text-muted p-18 text-center text-pretty">{onlyFavorites ? 'No favourites here yet. Star gear to pin it.' : 'Nothing matches.'}</div>
        )}
        {(parts ? [] : groups).map(([group, items]) => (
          <section key={group} className="selector__group">
            <button
              type="button"
              className="sticky top-0 z-2 grid grid-cols-[1fr_auto_1fr] items-center w-full border-0 h-30 py-0 px-10 cursor-pointer text-[12.5px] font-medium italic text-[#d5d6da] [background:linear-gradient(#26282d,#1f2125)] [box-shadow:0_1px_0_#000,inset_0_1px_0_rgba(255,255,255,0.05)] hover:text-white"
              aria-expanded={!collapsed.has(group)}
              title="Collapse or expand this group (⌘-click for every group)"
              onClick={(e) => toggleGroup(group, e.metaKey || e.ctrlKey)}
            >
              <span className="text-left not-italic text-[10.5px] text-faint tabular-nums">{items.length}</span>
              {group}
              <span className={`${selectorCaretClass} justify-self-end ${collapsed.has(group) ? '' : 'is-open'}`} aria-hidden="true" />
            </button>
            {!collapsed.has(group) && (
              <div className="grid grid-cols-2 gap-2 px-5 pt-6 pb-10">
                {items.map((g) => (
                  <div key={g.type} className="group/selectorRow relative min-w-0">
                    <GearTile
                      gear={g}
                      current={selected?.type === g.type}
                      onPick={() => choose(g)}
                      onDoublePick={() => hint?.type === g.type && addAnywhere(g)}
                      onKeyPick={() => choose(g) || addAnywhere(g)}
                    />
                    <FavouriteButton gear={g} on={favorites.includes(g.type)} onToggle={() => toggleFavorite(g.type)} />
                  </div>
                ))}
              </div>
            )}
          </section>
        ))}
      </div>
      {hint && (
        <div
          role="status"
          className="py-9 px-12 text-[11.5px] leading-[1.45] text-[#d5d6da] text-pretty [border-top:1px_solid_#000] [background:linear-gradient(#2a2c31,#1f2125)] [animation:rise-in_0.16s_ease-out] motion-reduce:[animation:none]"
        >
          To add <strong className="font-semibold text-white">{hint.name}</strong>, drag it to where the chain lights up white, or double-click it.
        </div>
      )}
    </aside>
  );
}

function SearchBox({ value, onChange }: { value: string; onChange: (query: string) => void }) {
  return (
    <div className="relative flex px-8 pt-8 pb-7 [background-color:var(--frame-1)]">
      <span className="absolute left-17 top-0 bottom-0 grid place-items-center text-faint pointer-events-none">
        <SearchIcon />
      </span>
      <input
        className={`${selectorSearchClass} [&&]:pl-30 [&&]:pr-28 flex-1 min-w-0`}
        placeholder="Search gear"
        aria-label="Search gear"
        value={value}
        onChange={(e) => onChange(e.target.value)}
        onKeyDown={(e) => e.key === 'Escape' && onChange('')}
      />
      {value && (
        <button
          type="button"
          className={`${iconBtnClass} absolute right-10 top-0 bottom-0 my-auto`}
          aria-label="Clear the search"
          title="Clear the search"
          onClick={() => onChange('')}
        >
          ×
        </button>
      )}
    </div>
  );
}

function FavouriteButton({ gear, on, onToggle }: { gear: GearInfo; on: boolean; onToggle: () => void }) {
  return (
    <button
      type="button"
      className={`absolute top-3 right-3 size-24 border-0 rounded-[5px] [background:none] cursor-pointer text-faint grid place-items-center opacity-0 [transition:opacity_0.12s,color_0.12s] group-hover/selectorRow:opacity-100 focus-visible:opacity-100 [&.is-on]:opacity-100 hover:text-ink [&.is-on]:text-path ${on ? 'is-on' : ''}`}
      aria-pressed={on}
      aria-label={`${on ? 'Unstar' : 'Star'} ${gear.name}`}
      title={on ? 'Remove from favourites' : 'Add to favourites'}
      onClick={onToggle}
    >
      <StarIcon filled={on} />
    </button>
  );
}

function SearchIcon() {
  return (
    <svg viewBox="0 0 24 24" width="14" height="14" aria-hidden="true">
      <path d="M16 16l5 5M18 10.5a7.5 7.5 0 1 1-15 0 7.5 7.5 0 0 1 15 0z" fill="none" stroke="currentColor" strokeWidth="2" strokeLinecap="round" />
    </svg>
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
