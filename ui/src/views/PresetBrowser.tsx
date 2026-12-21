// Preset Browser (the reference app 7.2), in three columns: search, all or
// favourites and folders; tags by category (several at once); and the
// results, sortable by clicking a column header, with a favourite star.
// Click a preset to load it, double-click to load it and close.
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
import { CloseIcon, ExportIcon, FolderIcon, ImportIcon, StarIcon } from './icons';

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
    <section className="presets" aria-label="Preset Browser">
      <header className="presets__header">
        <h2 className="presets__title">Presets</h2>
        <span className="presets__count">
          {results.length === list.presets.length ? `${list.presets.length} presets` : `${results.length} of ${list.presets.length}`}
        </span>
        <div className="top-bar__spacer" />
        <button
          type="button"
          className="btn btn--small btn--icon"
          onClick={rig.importPreset}
          title="Import a preset file into your library: an OpenRig preset (.openrig), or a Guitar Rig rack (.ngrr) or AmpliTube 5 preset (.at5p), which is rebuilt from OpenRig's gear"
        >
          <ImportIcon />
          Import…
        </button>
        <button type="button" className="btn btn--small btn--icon" onClick={rig.exportPreset} title="Export the current rig as a .openrig file">
          <ExportIcon />
          Export…
        </button>
        <button type="button" className="icon-btn" aria-label="Close the Preset Browser" title="Close the Preset Browser" onClick={onClose}>
          <CloseIcon />
        </button>
      </header>

      <div className="presets__columns">
        <div className="presets__col presets__col--search">
          <input
            className="selector__search"
            type="search"
            placeholder="Search presets…"
            aria-label="Search presets"
            value={query}
            onChange={(e) => setQuery(e.target.value)}
            autoFocus
          />
          <div className="seg" role="radiogroup" aria-label="Show">
            {[false, true].map((fav) => (
              <button
                key={String(fav)}
                type="button"
                role="radio"
                aria-checked={favoritesOnly === fav}
                className={`seg__btn${favoritesOnly === fav ? ' is-on' : ''}`}
                title={fav ? 'Show only the presets you starred' : 'Show every preset'}
                onClick={() => setFavoritesOnly(fav)}
              >
                {fav ? 'Favourites' : 'All'}
              </button>
            ))}
          </div>
          <div className="presets__section-title">Folders</div>
          <div className="presets__list" role="listbox" aria-label="Folders">
            {['', ...folders].map((f) => {
              const depth = f ? f.split('/').length - 1 : 0;
              return (
                <button
                  key={f || 'all'}
                  type="button"
                  role="option"
                  aria-selected={folder === f}
                  className={`presets__item${folder === f ? ' is-on' : ''}`}
                  style={{ paddingLeft: 10 + depth * 14 }}
                  onClick={() => setFolder(f)}
                >
                  <FolderIcon />
                  <span className="presets__item-label">{f ? f.split('/').at(-1) : 'All Presets'}</span>
                </button>
              );
            })}
          </div>
        </div>

        <div className="presets__col presets__col--tags">
          <div className="presets__tags-head">
            <span className="presets__section-title">Tags</span>
            <button type="button" className="link-btn" disabled={!anyTags} title="Clear every tag filter" onClick={() => setTags(noTags())}>
              Clear
            </button>
          </div>
          <div className="presets__tag-scroll">
            {tagCategories.map(({ id, label }) => {
              const counts = tagCounts(list.presets, filter, id);
              return (
                <div key={id} className="presets__tag-group">
                  <div className="presets__group-title">{label}</div>
                  {tagOptions(id).map((t) => {
                    const on = tags[id].includes(t);
                    const n = counts.get(t) ?? 0;
                    return (
                      <button
                        key={t}
                        type="button"
                        aria-pressed={on}
                        className={`presets__item presets__tag${on ? ' is-on' : ''}${n === 0 && !on ? ' is-empty' : ''}`}
                        onClick={(e) => pickTag(id, t, e)}
                      >
                        <span className="presets__check" aria-hidden="true" />
                        <span className="presets__item-label">{t}</span>
                        <span className="presets__n">{n}</span>
                      </button>
                    );
                  })}
                </div>
              );
            })}
          </div>
        </div>

        <div className="presets__col presets__col--results">
          <div className="presets__table" role="grid" aria-label="Presets" aria-rowcount={results.length}>
            <div className="presets__row presets__row--head" role="row">
              <span className="presets__star-cell" role="columnheader" aria-label="Favourite" />
              {columns.map((c) => (
                <button
                  key={c.key}
                  type="button"
                  role="columnheader"
                  aria-sort={sort === c.key ? (descending ? 'descending' : 'ascending') : 'none'}
                  className={`presets__th presets__th--${c.key}${sort === c.key ? ' is-sorted' : ''}`}
                  title={`Sort by ${c.label.toLowerCase()}; click again to reverse`}
                  onClick={() => sortBy(c.key)}
                >
                  {c.label}
                  {sort === c.key && <span className="presets__sort">{descending ? '▾' : '▴'}</span>}
                </button>
              ))}
            </div>
            <div className="presets__body">
              {results.map((p) => {
                const fav = favorites.includes(p.id);
                return (
                  <div
                    key={p.id}
                    role="row"
                    aria-selected={p.id === currentId}
                    className={`presets__row${p.id === currentId ? ' is-current' : ''}`}
                    title={p.description || undefined}
                    onClick={() => void rig.loadPreset(p.id)}
                    onDoubleClick={onClose}
                    onContextMenu={(e) => {
                      e.preventDefault();
                      setMenu({ x: e.clientX, y: e.clientY, preset: p });
                    }}
                  >
                    <span className="presets__star-cell" role="gridcell">
                      <button
                        type="button"
                        className={`presets__star${fav ? ' is-on' : ''}`}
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
                    <span className="presets__cell presets__cell--name" role="gridcell">
                      <span className="presets__name">{p.name}</span>
                      <span className="presets__sub">
                        {p.factory ? 'Factory' : folderOf(p.id)}
                        {p.gear.length > 0 && ` · ${p.gear.join(', ')}`}
                      </span>
                    </span>
                    <span className="presets__cell presets__cell--instrument" role="gridcell">
                      {p.tags.instrument}
                    </span>
                    <span className="presets__cell presets__cell--style" role="gridcell">
                      {p.tags.style.join(', ')}
                    </span>
                    <span className="presets__cell presets__cell--character" role="gridcell">
                      {p.tags.character.join(', ')}
                    </span>
                    <span className="presets__cell presets__cell--author" role="gridcell">
                      {p.author}
                    </span>
                  </div>
                );
              })}
              {results.length === 0 && (
                <div className="selector__empty">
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
