// Preset Browser (the reference app 7.2), in three columns: search, all or
// favourites and folders; tags by category (several at once); and the
// results, sortable by clicking a column header, with a favourite star.
// Click a preset to load it, double-click to load it and close.
import {
  btnClass,
  iconBtnClass,
  presetsCellClass,
  presetsColClass,
  presetsItemClass,
  presetsRowClass,
  presetsSectionTitleClass,
  segBtnClass,
  segClass,
  selectorSearchClass,
} from '../ui/classes';
import { useMemo, useState, type MouseEvent } from 'react';
import type { PresetSummary } from '../bridge/types';
import { ContextMenu, type MenuItem } from '../components/ContextMenu';
import { Confirm } from '../components/Modal';
import {
  filterPresets,
  folderOf,
  foldersOf,
  noTags,
  tagCategories,
  tagCounts,
  tagsOf,
  type PresetFilter,
  type SortKey,
  type TagCategory,
} from '../state/presets';
import { useRig } from '../state/rig';
import { useSetting } from '../state/settings';
import type { PresetList } from '../state/usePresetList';
import { CloseIcon, ExportIcon, FolderIcon, ImportIcon, StarIcon } from '../components/icons';

const columns: { key: SortKey; label: string }[] = [
  { key: 'name', label: 'Name' },
  { key: 'instrument', label: 'Instrument' },
  { key: 'style', label: 'Style' },
  { key: 'character', label: 'Character' },
  { key: 'author', label: 'Author' },
];

export function PresetBrowser({ list, onClose }: { list: PresetList; onClose: () => void }) {
  const rig = useRig();
  const currentId = rig.rig?.session.preset.id ?? '';
  const [favorites, setFavorites] = useSetting<string[]>('presets.favorites', []);
  const [query, setQuery] = useState('');
  const [favoritesOnly, setFavoritesOnly] = useState(false);
  const [folder, setFolder] = useState('');
  const [tags, setTags] = useState(noTags);
  const [sort, setSort] = useSetting<SortKey>('presets.sort', 'name');
  const [descending, setDescending] = useState(false);
  const [menu, setMenu] = useState<{ x: number; y: number; preset: PresetSummary } | null>(null);
  const [deleting, setDeleting] = useState<PresetSummary | null>(null);

  const filter: PresetFilter = { query, favoritesOnly, favorites, folder, tags, sort, descending };
  const results = useMemo(() => filterPresets(list.presets, filter), [list.presets, query, favoritesOnly, favorites, folder, tags, sort, descending]); // eslint-disable-line react-hooks/exhaustive-deps
  const folders = useMemo(() => foldersOf(list.presets), [list.presets]);

  // Tags offered: the standard ones plus any a preset uses.
  const tagOptions = (category: TagCategory) => {
    const used = new Set(list.presets.flatMap((p) => tagsOf(p, category)));
    return [...new Set([...list.vocabulary[category], ...used])];
  };

  // Click a tag to show only it; Cmd/Ctrl or Shift-click to add more (as in
  // The reference app). Clicking the only selected tag clears it.
  const pickTag = (category: TagCategory, tag: string, e: MouseEvent) => {
    setTags((prev) => {
      const selected = prev[category];
      const multi = e.metaKey || e.ctrlKey || e.shiftKey;
      let next: string[];
      if (multi) next = selected.includes(tag) ? selected.filter((t) => t !== tag) : [...selected, tag];
      else next = selected.length === 1 && selected[0] === tag ? [] : [tag];
      return { ...prev, [category]: next };
    });
  };

  const toggleFavorite = (id: string) => setFavorites(favorites.includes(id) ? favorites.filter((f) => f !== id) : [...favorites, id]);

  const sortBy = (key: SortKey) => {
    if (key === sort) setDescending(!descending);
    else {
      setSort(key);
      setDescending(false);
    }
  };

  const anyTags = tagCategories.some(({ id }) => tags[id].length > 0);

  const menuItems = (p: PresetSummary): MenuItem[] => [
    { label: 'Load', action: () => void rig.loadPreset(p.id) },
    { label: favorites.includes(p.id) ? 'Remove from Favourites' : 'Add to Favourites', action: () => toggleFavorite(p.id) },
    { label: 'Delete…', action: () => setDeleting(p), danger: true, disabled: p.factory },
  ];

  return (
    <section
      className="presets [grid-column:1_/_-1] [grid-row:2_/_4] z-2 min-h-0 flex flex-col bg-[#111215] [box-shadow:0_10px_30px_rgba(0,0,0,0.6)] [animation:rise-in_0.18s_var(--ease-out)]"
      aria-label="Preset Browser"
    >
      <header className="[background-color:var(--frame-1)] [background-image:linear-gradient(rgba(255,255,255,0.035),rgba(0,0,0,0.18))] flex items-center gap-8 h-40 py-0 pr-8 pl-14 [border-bottom:1px_solid_#000] [box-shadow:var(--bevel)]">
        <h2 className="m-0 font-display font-bold text-[16px] tracking-[0.08em] uppercase">Presets</h2>
        <span className="text-faint text-[11.5px] tabular-nums">
          {results.length === list.presets.length ? `${list.presets.length} presets` : `${results.length} of ${list.presets.length}`}
        </span>
        <div className="flex-1" />
        <button
          type="button"
          className={`${btnClass} is-small is-icon`}
          onClick={rig.importPreset}
          title="Import a preset file into your library: an OpenRig preset (.openrig), or a Guitar Rig rack (.ngrr) or AmpliTube 5 preset (.at5p), which is rebuilt from OpenRig's gear"
        >
          <ImportIcon />
          Import…
        </button>
        <button type="button" className={`${btnClass} is-small is-icon`} onClick={rig.exportPreset} title="Export the current rig as a .openrig file">
          <ExportIcon />
          Export…
        </button>
        <button type="button" className={iconBtnClass} aria-label="Close the Preset Browser" title="Close the Preset Browser" onClick={onClose}>
          <CloseIcon />
        </button>
      </header>

      <div className="flex-1 min-h-0 grid grid-cols-[210px_200px_minmax(0,1fr)] [@media_(max-width:_1180px)]:grid-cols-[180px_170px_minmax(0,1fr)]">
        <div className={`${presetsColClass} is-search`}>
          <input
            className={selectorSearchClass}
            type="search"
            placeholder="Search presets…"
            aria-label="Search presets"
            value={query}
            onChange={(e) => setQuery(e.target.value)}
            autoFocus
          />
          <div className={segClass} role="radiogroup" aria-label="Show">
            {[false, true].map((fav) => (
              <button
                key={String(fav)}
                type="button"
                role="radio"
                aria-checked={favoritesOnly === fav}
                className={`${segBtnClass} ${favoritesOnly === fav ? 'is-on' : ''}`}
                title={fav ? 'Show only the presets you starred' : 'Show every preset'}
                onClick={() => setFavoritesOnly(fav)}
              >
                {fav ? 'Favourites' : 'All'}
              </button>
            ))}
          </div>
          <div className={presetsSectionTitleClass}>Folders</div>
          <div className="flex-1 overflow-y-auto flex flex-col gap-1" role="listbox" aria-label="Folders">
            {['', ...folders].map((f) => {
              const depth = f ? f.split('/').length - 1 : 0;
              return (
                <button
                  key={f || 'all'}
                  type="button"
                  role="option"
                  aria-selected={folder === f}
                  className={`${presetsItemClass} ${folder === f ? 'is-on' : ''}`}
                  style={{ paddingLeft: 10 + depth * 14 }}
                  onClick={() => setFolder(f)}
                >
                  <FolderIcon />
                  <span className="truncate flex-1 min-w-0">{f ? f.split('/').at(-1) : 'All Presets'}</span>
                </button>
              );
            })}
          </div>
        </div>

        <div className={`${presetsColClass} is-tags`}>
          <div className="flex items-center justify-between pt-14 pb-2 pr-10 pl-12">
            <span className={presetsSectionTitleClass}>Tags</span>
            <button
              type="button"
              className="[background:none] border-0 py-2 px-4 text-path text-[11.5px] font-semibold cursor-pointer disabled:text-faint disabled:cursor-default"
              disabled={!anyTags}
              title="Clear every tag filter"
              onClick={() => setTags(noTags())}
            >
              Clear
            </button>
          </div>
          <div className="flex-1 overflow-y-auto px-6 pt-0 pb-14">
            {tagCategories.map(({ id, label }) => {
              const counts = tagCounts(list.presets, filter, id);
              return (
                <div key={id} className="presets__tag-group">
                  <div className="px-10 pt-10 pb-3 text-[10.5px] font-bold tracking-[0.1em] uppercase text-faint">{label}</div>
                  {tagOptions(id).map((t) => {
                    const on = tags[id].includes(t);
                    const n = counts.get(t) ?? 0;
                    return (
                      <button
                        key={t}
                        type="button"
                        aria-pressed={on}
                        className={`${presetsItemClass} group/presetsTag pt-4 pb-4 [&.is-empty]:opacity-40 ${on ? 'is-on' : ''} ${n === 0 && !on ? 'is-empty' : ''}`}
                        onClick={(e) => pickTag(id, t, e)}
                      >
                        <span
                          className="size-13 relative flex-none rounded-[3px] [background:var(--well)] [border:1px_solid_#3c3f46] [box-shadow:inset_0_1px_2px_rgba(0,0,0,0.8)] group-[.is-on]/presetsTag:[background:linear-gradient(#f7d27a,#dca52b)] group-[.is-on]/presetsTag:border-[#6b4f10] group-[.is-on]/presetsTag:[box-shadow:0_0_6px_rgba(242,193,78,0.4)] group-[.is-on]/presetsTag:after:content-[''] group-[.is-on]/presetsTag:after:absolute group-[.is-on]/presetsTag:after:left-3.5 group-[.is-on]/presetsTag:after:top-0.5 group-[.is-on]/presetsTag:after:w-3 group-[.is-on]/presetsTag:after:h-7 group-[.is-on]/presetsTag:after:[border:solid_#1c1503] [&&]:group-[.is-on]/presetsTag:after:[border-width:0_1.6px_1.6px_0] group-[.is-on]/presetsTag:after:[transform:rotate(45deg)]"
                          aria-hidden="true"
                        />
                        <span className="truncate flex-1 min-w-0">{t}</span>
                        <span className="text-[10.5px] font-semibold text-faint tabular-nums">{n}</span>
                      </button>
                    );
                  })}
                </div>
              );
            })}
          </div>
        </div>

        <div className={`${presetsColClass} is-results`}>
          <div className="flex-1 min-h-0 flex flex-col" role="grid" aria-label="Presets" aria-rowcount={results.length}>
            <div className={`${presetsRowClass} is-head`} role="row">
              <span className="grid place-items-center" role="columnheader" aria-label="Favourite" />
              {columns.map((c) => (
                <button
                  key={c.key}
                  type="button"
                  role="columnheader"
                  aria-sort={sort === c.key ? (descending ? 'descending' : 'ascending') : 'none'}
                  className={`h-full min-w-0 py-0 px-10 border-0 [background:none] text-left cursor-pointer text-muted flex items-center whitespace-nowrap overflow-hidden font-display text-[12px] font-bold tracking-[0.12em] uppercase [&&]:hover:text-ink [&.is-sorted]:text-ink [@media_(max-width:_1180px)]:[&.is-author]:hidden is-${c.key} ${sort === c.key ? 'is-sorted' : ''}`}
                  title={`Sort by ${c.label.toLowerCase()}; click again to reverse`}
                  onClick={() => sortBy(c.key)}
                >
                  {c.label}
                  {sort === c.key && <span className="ml-5 text-path">{descending ? '▾' : '▴'}</span>}
                </button>
              ))}
            </div>
            <div className="presetsBody flex-1 overflow-y-auto [scrollbar-gutter:stable]">
              {results.map((p) => {
                const fav = favorites.includes(p.id);
                return (
                  <div
                    key={p.id}
                    role="row"
                    aria-selected={p.id === currentId}
                    className={`${presetsRowClass} ${p.id === currentId ? 'is-current' : ''}`}
                    title={p.description || undefined}
                    onClick={() => void rig.loadPreset(p.id)}
                    onDoubleClick={onClose}
                    onContextMenu={(e) => {
                      e.preventDefault();
                      setMenu({ x: e.clientX, y: e.clientY, preset: p });
                    }}
                  >
                    <span className="grid place-items-center" role="gridcell">
                      <button
                        type="button"
                        className={`size-26 border-0 rounded-[5px] [background:none] cursor-pointer text-faint grid place-items-center opacity-45 [transition:opacity_0.12s,color_0.12s] [&&]:group-hover/presetsRow:opacity-100 focus-visible:opacity-100 hover:text-ink [&.is-on]:text-path [&.is-on]:opacity-100 [&.is-on]:[filter:drop-shadow(0_0_4px_rgba(242,193,78,0.5))] ${fav ? 'is-on' : ''}`}
                        aria-label={fav ? `Remove ${p.name} from favourites` : `Add ${p.name} to favourites`}
                        aria-pressed={fav}
                        title={fav ? 'Remove from favourites' : 'Add to favourites'}
                        onClick={(e) => {
                          e.stopPropagation();
                          toggleFavorite(p.id);
                        }}
                      >
                        <StarIcon filled={fav} />
                      </button>
                    </span>
                    <span className={`${presetsCellClass} is-name`} role="gridcell">
                      <span className="overflow-hidden text-ellipsis font-semibold text-[13px] text-ink group-[.is-current]/presetsRow:text-[#f4e3b5]">
                        {p.name}
                      </span>
                      <span className="overflow-hidden text-ellipsis text-[10.5px] text-faint">
                        {p.factory ? 'Factory' : folderOf(p.id)}
                        {p.gear.length > 0 && ` · ${p.gear.join(', ')}`}
                      </span>
                    </span>
                    <span className={`${presetsCellClass} is-instrument`} role="gridcell">
                      {p.tags.instrument}
                    </span>
                    <span className={`${presetsCellClass} is-style`} role="gridcell">
                      {p.tags.style.join(', ')}
                    </span>
                    <span className={`${presetsCellClass} is-character`} role="gridcell">
                      {p.tags.character.join(', ')}
                    </span>
                    <span className={`${presetsCellClass} is-author`} role="gridcell">
                      {p.author}
                    </span>
                  </div>
                );
              })}
              {results.length === 0 && (
                <div className="text-muted p-18 text-center text-pretty">
                  {list.presets.length === 0 ? 'Loading presets…' : 'No presets match. Try fewer tags or a shorter search.'}
                </div>
              )}
            </div>
          </div>
        </div>
      </div>

      {menu && <ContextMenu x={menu.x} y={menu.y} items={menuItems(menu.preset)} onClose={() => setMenu(null)} />}
      {deleting && (
        <Confirm
          title="Delete Preset"
          message={
            <>
              Delete <strong>{deleting.name}</strong>? This removes the file from your presets folder.
            </>
          }
          confirmLabel="Delete"
          danger
          onConfirm={() => void rig.deletePreset(deleting.id)}
          onClose={() => setDeleting(null)}
        />
      )}
    </section>
  );
}
