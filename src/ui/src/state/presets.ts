// The Preset Browser's filtering and ordering, kept free of React and the
// bridge so it can be unit tested (presets.test.ts).
import type { PresetSummary } from '../bridge/types';

// "Factory", "User" or "User/Live" for a preset in a user subfolder.
export function folderOf(id: string): string {
  if (id.startsWith('factory/')) return 'Factory';
  const parts = id.split('/');
  return ['User', ...parts.slice(1, -1)].join('/');
}

// Every folder, parents before children: Factory, User, User/Live, ...
export function foldersOf(presets: PresetSummary[]): string[] {
  const set = new Set<string>(['Factory', 'User']);
  for (const p of presets) {
    const parts = folderOf(p.id).split('/');
    for (let i = 1; i <= parts.length; i++) set.add(parts.slice(0, i).join('/'));
  }
  return [...set].sort((a, b) => (a === 'Factory' ? -1 : b === 'Factory' ? 1 : a.localeCompare(b)));
}

export type TagCategory = 'instrument' | 'style' | 'character';
export const tagCategories: { id: TagCategory; label: string }[] = [
  { id: 'instrument', label: 'Instrument' },
  { id: 'style', label: 'Style' },
  { id: 'character', label: 'Character' },
];

export const tagsOf = (p: PresetSummary, category: TagCategory): string[] =>
  category === 'instrument' ? (p.tags.instrument ? [p.tags.instrument] : []) : p.tags[category];

export type SortKey = 'name' | 'instrument' | 'style' | 'character' | 'author';

export interface PresetFilter {
  query: string;
  favoritesOnly: boolean;
  favorites: string[];
  folder: string; // '' for all
  tags: Record<TagCategory, string[]>;
  sort: SortKey;
  descending: boolean;
}

export const noTags = (): Record<TagCategory, string[]> => ({ instrument: [], style: [], character: [] });

// Search covers the name, description, author, every tag and the gear used,
// so "redline" finds every preset built on that amp.
function matchesQuery(p: PresetSummary, query: string): boolean {
  const words = query.toLowerCase().split(/\s+/).filter(Boolean);
  if (words.length === 0) return true;
  const text = [p.name, p.description, p.author, p.tags.instrument, ...p.tags.style, ...p.tags.character, ...p.tags.other, ...p.gear].join(' ').toLowerCase();
  return words.every((w) => text.includes(w));
}

const inFolder = (p: PresetSummary, folder: string) => {
  if (!folder) return true;
  const f = folderOf(p.id);
  return f === folder || f.startsWith(`${folder}/`);
};

// Within a tag category any selected tag matches; across categories all must.
function matchesTags(p: PresetSummary, tags: Record<TagCategory, string[]>, skip?: TagCategory): boolean {
  return tagCategories.every(({ id }) => id === skip || tags[id].length === 0 || tagsOf(p, id).some((t) => tags[id].includes(t)));
}

function matchesBase(p: PresetSummary, f: PresetFilter): boolean {
  return (!f.favoritesOnly || f.favorites.includes(p.id)) && inFolder(p, f.folder) && matchesQuery(p, f.query);
}

const sortText = (p: PresetSummary, key: SortKey): string => {
  if (key === 'name') return p.name;
  if (key === 'author') return p.author;
  return tagsOf(p, key).join(', ');
};

export function filterPresets(presets: PresetSummary[], f: PresetFilter): PresetSummary[] {
  const out = presets.filter((p) => matchesBase(p, f) && matchesTags(p, f.tags));
  const collator = new Intl.Collator(undefined, { numeric: true, sensitivity: 'base' });
  out.sort((a, b) => {
    // Empty values sink to the bottom either way; ties fall back to the name.
    const x = sortText(a, f.sort);
    const y = sortText(b, f.sort);
    if (!x !== !y) return x ? -1 : 1;
    const order = collator.compare(x, y) || collator.compare(a.name, b.name);
    return f.descending ? -order : order;
  });
  return out;
}

// How many presets each tag would show, given every other filter: the
// numbers next to the tags in the browser's second column.
export function tagCounts(presets: PresetSummary[], f: PresetFilter, category: TagCategory): Map<string, number> {
  const counts = new Map<string, number>();
  for (const p of presets) {
    if (!matchesBase(p, f) || !matchesTags(p, f.tags, category)) continue;
    for (const t of tagsOf(p, category)) counts.set(t, (counts.get(t) ?? 0) + 1);
  }
  return counts;
}

// Prev/next through the list in the browser's order. From an unsaved rig,
// next goes to the first preset and previous to the last.
export function stepPreset(order: string[], current: string, delta: 1 | -1): string | undefined {
  if (order.length === 0) return undefined;
  const i = order.indexOf(current);
  if (i < 0) return delta > 0 ? order[0] : order[order.length - 1];
  return order[(i + delta + order.length) % order.length];
}

// A place in the Program Change table, as the Live pads and the Top Bar show it.
export const padNumber = (program: number) => `P${String(program + 1).padStart(3, '0')}`;

// The first place a preset has in the table, or null.
export function programOf(programs: Record<string, string>, id: string): number | null {
  const places = Object.keys(programs)
    .filter((n) => programs[n] === id)
    .map(Number);
  return places.length ? Math.min(...places) : null;
}
