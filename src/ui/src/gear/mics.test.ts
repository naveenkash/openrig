import { expect, it } from 'vitest';
import catalog from '../bridge/generated/catalog.json';
import { micLooks } from './mics';

const files = import.meta.glob('../../public/art/*.webp');
const has = (name: string) => `../../public/art/${name}.webp` in files;
const params: { id: string; choices?: string[] }[] = catalog.flatMap((gear) => gear.params);
const choices = (id: string) => params.find((param) => param.id === id)?.choices ?? [];

it('there is a picture of every mic', () => {
  expect(micLooks).toHaveLength(choices('mic1.model').length);
  expect(micLooks.filter((look) => !has(`mic.${look}`))).toEqual([]);
});

it('there is a picture of every room, large and small', () => {
  const rooms = choices('room.type').map((_, i) => `room${i}`);
  expect(rooms.length).toBeGreaterThan(0);
  expect(rooms.filter((name) => !has(name) || !has(`${name}.small`))).toEqual([]);
});
