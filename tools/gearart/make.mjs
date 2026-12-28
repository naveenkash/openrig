#!/usr/bin/env node
// Makes the pictures of the gear in src/ui/public/art with Blender.
//
//   node tools/gearart/make.mjs                      everything (about half an hour)
//   node tools/gearart/make.mjs amp.amberline knob.  only what starts with one of these
//
// What a piece looks like comes from src/ui/src/gear/looks.ts, and where its
// controls are from geometry.json, which measure.mjs reads off the interface.
import { spawn } from 'node:child_process';
import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { overhang } from '../../src/ui/src/components/art.ts';
import { micBodies } from '../../src/ui/src/gear/mics.ts';
import { lookFor } from '../../src/ui/src/gear/looks.ts';

const here = dirname(fileURLToPath(import.meta.url));
const root = join(here, '../..');
const out = join(root, 'src/ui/public/art');
const read = (path) => JSON.parse(readFileSync(path, 'utf8'));
const catalog = read(join(root, 'src/ui/src/bridge/generated/catalog.json'));
const geometry = read(join(here, 'geometry.json'));
const SPEAKERS = 20;

const sheets = ['knob.amp', 'knob.gold', 'knob.chrome', 'knob.pedal', 'knob.cream', 'knob.rack', ...['amp', 'gold', 'chrome', 'pedal', 'cream'].map((knob) => `knob.${knob}.pedal`), 'toggle', 'footswitch', 'jewel', 'rocker'];
const parts = ['treadle', 'lead', 'elbow', 'end', 'rail', 'bay', 'plate', 'box', 'stand', 'clamp', 'weight', 'overheads', ...Array.from({ length: SPEAKERS }, (_, i) => `speaker${i}`)];
const rooms = ['studio', 'boards', ...Array.from({ length: 8 }, (_, i) => `room${i}`)];
const items = [
  ...sheets.map((type) => ({ kind: 'sheet', type, scale: 1.5 })),
  ...parts.map((type) => ({ kind: 'part', type, scale: 3 })),
  ...Object.entries(micBodies).map(([look, body]) => ({ kind: 'mic', type: `mic.${look}`, look, ...body, scale: 4 })),
  ...rooms.map((type) => ({ kind: 'room', type, scale: 2 })),
  ...catalog
    .filter((gear) => geometry[gear.type])
    .map((gear, i) => {
      const look = lookFor(gear.type, gear.category);
      const g = geometry[gear.type];
      const shape = g.rocker ? 'rocker' : look.shape;
      const unit = { kind: 'unit', type: gear.type, name: gear.name, shape, look, geometry: g, seed: i % 17, margin: overhang[shape], scale: shape === 'pedal' || shape === 'rocker' ? 2.5 : 2 };
      // An amp whose lead can be moved: the plain picture has it in the socket it starts in, and there is one for each other.
      const input = gear.params?.find((p) => p.id === 'input' && p.kind === 'choice');
      if (!input) return [unit];
      return input.choices.map((_, plug) => ({ ...unit, type: plug === input.default ? gear.type : `${gear.type}.in${plug}`, geometry: { ...g, plug } }));
    })
    .flat(),
];

const wanted = process.argv.slice(2);
const chosen = wanted.length ? items.filter((item) => wanted.some((w) => item.type.startsWith(w))) : items;
if (!chosen.length) throw new Error(`Nothing starts with ${wanted.join(' or ')}`);
mkdirSync(out, { recursive: true });

const font = (name) => join(root, 'node_modules/@fontsource', name);
const fonts = {
  script: font('yellowtail/files/yellowtail-latin-400-normal.woff'),
  block: font('barlow-condensed/files/barlow-condensed-latin-800-normal.woff'),
};
for (const path of Object.values(fonts)) if (!existsSync(path)) throw new Error(`Missing ${path}: run npm ci`);

// Two Blenders side by side: one's scene is built while the other's picture is on the GPU.
const run = (share, n) =>
  new Promise((resolve, reject) => {
    const job = join(tmpdir(), `gearart-${process.pid}-${n}.json`);
    writeFileSync(job, JSON.stringify({ fonts, out, samples: 64, items: share }));
    const blender = spawn('blender', ['-b', '--python-exit-code', '1', '-P', join(here, 'render.py'), '--', job], { stdio: ['ignore', 'pipe', 'inherit'] });
    let log = '';
    blender.stdout.on('data', (data) => {
      log += data;
      for (const [, name] of String(data).matchAll(/^done (\S+)/gm)) console.log(name);
    });
    blender.on('close', (code) => (code === 0 ? resolve() : reject(new Error(log.slice(-3000)))));
  });
const shares = [chosen.filter((_, i) => i % 2 === 0), chosen.filter((_, i) => i % 2 === 1)].filter((share) => share.length);
await Promise.all(shares.map(run));
