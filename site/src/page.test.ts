import { existsSync } from 'node:fs';
import { expect, test } from 'vitest';
import catalog from '../../src/ui/src/bridge/generated/catalog.json';
import gear from './data/gear.json';
import { render } from './prerender';
import { pictureOf, smallPictureOf, type Gear } from './text';

const html = render();

test('all the gear in the app is on the page, by the same name', () => {
  const facts = ({ type, category, group, name, description, basedOn }: Omit<Gear, 'wall' | 'width' | 'height'>) => ({
    type,
    category,
    group,
    name,
    description,
    basedOn,
  });
  const byType = (a: { type: string }, b: { type: string }) => a.type.localeCompare(b.type);
  const own = catalog.filter((g) => ['amp', 'cab', 'stomp', 'rack'].includes(g.category)); // a capture is someone else's amp
  expect(gear.map(facts).sort(byType)).toEqual(own.map(facts).sort(byType));
  expect(gear.flatMap((g) => [pictureOf(g.type), smallPictureOf(g.type)]).filter((f) => !existsSync(new URL(`../public/${f}`, import.meta.url)))).toEqual([]);
});

test('the numbers in the text are the numbers of things', () => {
  const count = (category: string) => catalog.filter((g) => g.category === category).length;
  expect([count('amp'), count('cab'), count('stomp'), count('rack')]).toEqual([34, 29, 54, 39]);
  expect(html).toContain('thirty-four amps, twenty-nine cabs, fifty-four pedals and thirty-nine rack units');
});

test('every section has a wall of its own colour behind it', () => {
  const walls = [...html.slice(html.indexOf('class="walls'), html.indexOf('<canvas')).matchAll(/background:var\(--wall-(\w+)\)/g)].map((m) => m[1]);
  const sections = [...html.matchAll(/<section[^>]*data-wall="(\w+)"/g)].map((m) => m[1]);
  expect(walls).toEqual(sections);
});

test('every picture, preset and link target on the page exists', () => {
  const files = [...html.matchAll(/(?:src|href)="((?:gear|shots|presets)\/[^"]+)"/g)].map((m) => m[1]);
  expect(files.length).toBeGreaterThan(40);
  expect(files.filter((f) => !existsSync(new URL(`../public/${f}`, import.meta.url)))).toEqual([]);
  const targets = [...html.matchAll(/href="#(\w+)"/g)].map((m) => m[1]);
  expect(targets.filter((id) => !html.includes(`id="${id}"`))).toEqual([]);
});
