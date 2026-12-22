import { describe, expect, it } from 'vitest';
import { aboutGear, matchesSearch } from './about';

const amp = { name: 'Porchlight', group: 'Clean', description: 'A small combo.', basedOn: 'Fender Deluxe Reverb' };

describe('what gear is based on', () => {
  it('follows the description, and is left out for our own designs', () => {
    expect(aboutGear(amp)).toBe('A small combo. Based on: Fender Deluxe Reverb.');
    expect(aboutGear({ name: 'Ribbon', basedOn: 'Royer R-121' })).toBe('Ribbon. Based on: Royer R-121.');
    expect(aboutGear({ ...amp, basedOn: '' })).toBe('A small combo.');
  });
  it('can be searched for', () => {
    expect(matchesSearch(amp, 'deluxe')).toBe(true);
    expect(matchesSearch(amp, 'clean')).toBe(true);
    expect(matchesSearch(amp, 'fuzz')).toBe(false);
  });
});
