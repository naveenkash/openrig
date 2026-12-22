import { describe, expect, it } from 'vitest';
import type { PresetSummary } from '../bridge/types';
import { filterPresets, folderOf, foldersOf, noTags, padNumber, programOf, stepPreset, tagCounts, type PresetFilter } from './presets';

const preset = (id: string, name: string, extra: Partial<PresetSummary> = {}): PresetSummary => ({
  id,
  name,
  author: '',
  description: '',
  factory: id.startsWith('factory/'),
  gear: [],
  tags: { instrument: 'Guitar', style: [], character: [], other: [] },
  ...extra,
});

const presets = [
  preset('factory/a', 'Arena Lead', { gear: ['Redline'], tags: { instrument: 'Guitar', style: ['Rock'], character: ['Lead'], other: [] } }),
  preset('factory/b', 'Deep Pocket', { tags: { instrument: 'Bass', style: ['Funk'], character: ['Clean'], other: [] } }),
  preset('factory/c', 'Blues 10', { tags: { instrument: 'Guitar', style: ['Blues', 'Rock'], character: ['Crunch'], other: [] } }),
  preset('user/Blues 9', 'Blues 9', { author: 'me', tags: { instrument: 'Guitar', style: ['Blues'], character: [], other: [] } }),
  preset('user/Live/Opener', 'Opener', { tags: { instrument: '', style: [], character: [], other: ['live'] } }),
];

const filter = (f: Partial<PresetFilter> = {}): PresetFilter => ({
  query: '',
  favoritesOnly: false,
  favorites: [],
  folder: '',
  tags: noTags(),
  sort: 'name',
  descending: false,
  ...f,
});

const names = (list: PresetSummary[]) => list.map((p) => p.name);

describe('preset folders', () => {
  it('maps ids to folders', () => {
    expect(folderOf('factory/x')).toBe('Factory');
    expect(folderOf('user/x')).toBe('User');
    expect(folderOf('user/Live/Gig/x')).toBe('User/Live/Gig');
  });
  it('lists parents before children', () => {
    expect(foldersOf([preset('user/Live/Gig/x', 'x')])).toEqual(['Factory', 'User', 'User/Live', 'User/Live/Gig']);
  });
});

describe('filterPresets', () => {
  it('sorts by name naturally', () => {
    expect(names(filterPresets(presets, filter()))).toEqual(['Arena Lead', 'Blues 9', 'Blues 10', 'Deep Pocket', 'Opener']);
  });
  it('searches names, tags and gear', () => {
    expect(names(filterPresets(presets, filter({ query: 'redline' })))).toEqual(['Arena Lead']);
    expect(names(filterPresets(presets, filter({ query: 'blues rock' })))).toEqual(['Blues 10']);
    expect(names(filterPresets(presets, filter({ query: 'LIVE' })))).toEqual(['Opener']);
  });
  it('ORs tags within a category and ANDs across categories', () => {
    const tags = { ...noTags(), style: ['Blues', 'Funk'] };
    expect(names(filterPresets(presets, filter({ tags })))).toEqual(['Blues 9', 'Blues 10', 'Deep Pocket']);
    expect(names(filterPresets(presets, filter({ tags: { ...tags, instrument: ['Guitar'] } })))).toEqual(['Blues 9', 'Blues 10']);
  });
  it('filters by folder and favourites', () => {
    expect(names(filterPresets(presets, filter({ folder: 'User' })))).toEqual(['Blues 9', 'Opener']);
    expect(names(filterPresets(presets, filter({ folder: 'User/Live' })))).toEqual(['Opener']);
    expect(names(filterPresets(presets, filter({ favoritesOnly: true, favorites: ['factory/b'] })))).toEqual(['Deep Pocket']);
  });
  it('sorts by a column with empty values last', () => {
    expect(names(filterPresets(presets, filter({ sort: 'author' })))[0]).toBe('Blues 9');
    expect(names(filterPresets(presets, filter({ sort: 'instrument' }))).at(-1)).toBe('Opener');
    expect(names(filterPresets(presets, filter({ sort: 'instrument', descending: true }))).at(-1)).toBe('Opener');
  });
});

describe('tagCounts', () => {
  it("counts each tag under the other filters, ignoring the category's own selection", () => {
    const f = filter({ tags: { ...noTags(), style: ['Funk'], instrument: ['Guitar'] } });
    const styles = tagCounts(presets, f, 'style');
    expect(styles.get('Blues')).toBe(2);
    expect(styles.get('Funk')).toBeUndefined(); // the only funk preset is a bass one
    expect(tagCounts(presets, f, 'instrument').get('Bass')).toBe(1);
  });
});

describe('stepPreset', () => {
  const order = ['a', 'b', 'c'];
  it('wraps around', () => {
    expect(stepPreset(order, 'c', 1)).toBe('a');
    expect(stepPreset(order, 'a', -1)).toBe('c');
  });
  it('starts at the ends from an unsaved rig', () => {
    expect(stepPreset(order, '', 1)).toBe('a');
    expect(stepPreset(order, '', -1)).toBe('c');
    expect(stepPreset([], '', 1)).toBeUndefined();
  });
});

describe('preset numbers', () => {
  it('finds the first place a preset has in the program table', () => {
    const programs = { '12': 'factory/a', '3': 'factory/a', '4': 'factory/b' };
    expect(programOf(programs, 'factory/a')).toBe(3);
    expect(programOf(programs, 'user/none')).toBeNull();
    expect(padNumber(3)).toBe('P004');
  });
});
