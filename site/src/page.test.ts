import { existsSync } from 'node:fs';
import { expect, test } from 'vitest';
import catalog from '../../src/ui/src/bridge/generated/catalog.json';
import gear from './data/gear.json';
import { render } from './prerender';

const html = render();

// The page shows what is in the version people can download. Gear added to
// the app since then joins it with the next release.
test("the gear on the page is in the app's catalog, by the same name", () => {
  const facts = ({ type, category, name, description }: { type: string; category: string; name: string; description: string }) => ({
    type,
    category,
    name,
    description,
  });
  expect(catalog.map(facts)).toEqual(expect.arrayContaining(gear.map(facts)));
});

test('the numbers in the text are the numbers of things', () => {
  const count = (category: string) => catalog.filter((g) => g.category === category).length;
  expect([count('amp'), count('cab'), count('stomp'), count('rack')]).toEqual([34, 29, 54, 39]);
  expect(html).toContain('thirty-four amps, twenty-nine cabs, fifty-four pedals and thirty-nine rack units');
  expect(gear.filter((g) => g.category === 'rack')).toHaveLength(39); // all of them are on the page
});

test('every section has a wall of its own colour behind it', () => {
  const walls = [...html.slice(html.indexOf('class="walls'), html.indexOf('<canvas')).matchAll(/background:var\(--wall-(\w+)\)/g)].map((m) => m[1]);
  const sections = [...html.matchAll(/<section[^>]*data-wall="(\w+)"/g)].map((m) => m[1]);
  expect(walls).toEqual(sections);
});

test('every picture, preset and link target on the page exists', () => {
  const files = [...html.matchAll(/(?:src|href)="((?:gear|shots|presets)\/[^"]+)"/g)].map((m) => m[1]);
  expect(files.length).toBeGreaterThan(60);
  expect(files.filter((f) => !existsSync(new URL(`../public/${f}`, import.meta.url)))).toEqual([]);
  const targets = [...html.matchAll(/href="#(\w+)"/g)].map((m) => m[1]);
  expect(targets.filter((id) => !html.includes(`id="${id}"`))).toEqual([]);
});
