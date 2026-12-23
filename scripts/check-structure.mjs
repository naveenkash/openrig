#!/usr/bin/env node
// Checks the rules about where code goes that no compiler or linter knows:
//   1. a layer includes or imports only the layers below it
//   2. files and functions stay small enough to read
//   3. the interface is styled with Tailwind; styles.css only draws gear
// What broke a rule before the rule existed is listed in structure-baseline.json.
// An entry may shrink or go, never grow:  scripts/check-structure.mjs --update
import { execFileSync } from 'node:child_process';
import { readFileSync, writeFileSync } from 'node:fs';
import { dirname, posix } from 'node:path';
import { fileURLToPath } from 'node:url';

process.chdir(posix.join(dirname(fileURLToPath(import.meta.url)), '..'));
const BASELINE = 'scripts/structure-baseline.json';

// Each layer, and all it may use besides itself.
const CPP_LAYERS = {
  dsp: [],
  engine: ['dsp'],
  gear: ['dsp', 'engine'],
  presets: ['dsp', 'engine', 'gear'],
  recorder: ['dsp', 'engine', 'gear', 'presets'],
  app: ['dsp', 'engine', 'gear', 'presets', 'recorder'],
  plugin: ['dsp', 'engine', 'gear', 'presets', 'recorder', 'app'],
};
const UI_LAYERS = {
  ui: [],
  bridge: [],
  state: ['bridge'],
  components: ['ui', 'bridge', 'state'],
  gear: ['ui', 'bridge', 'state', 'components'],
  views: ['ui', 'bridge', 'state', 'components', 'gear'],
};
const MAX_FILE = 500;
const MAX_FUNCTION = { cpp: 80, ts: 150 }; // a component's markup counts, so TypeScript gets more

const files = execFileSync('git', ['ls-files', '--cached', '--others', '--exclude-standard', 'src', 'site', 'tests', 'bench', 'tools'], { encoding: 'utf8' })
  .split('\n')
  .filter((f) => /\.(cpp|h|mm|ts|tsx|css)$/.test(f));
const read = (f) => {
  try {
    return readFileSync(f, 'utf8');
  } catch {
    return null; // deleted, but not yet in git
  }
};

const found = { layers: [], files: {}, functions: {}, css: [] };

function checkLayers(file, text) {
  const cpp = file.match(/^src\/(\w+)\/.*\.(cpp|h|mm)$/);
  if (cpp && CPP_LAYERS[cpp[1]])
    for (const [, to] of text.matchAll(/^#include "(\w+)\//gm))
      if (to !== cpp[1] && CPP_LAYERS[to] && !CPP_LAYERS[cpp[1]].includes(to)) found.layers.push(`${file} -> ${to}`);

  const ui = file.match(/^src\/ui\/src\/(\w+)\/.*\.tsx?$/);
  if (ui && UI_LAYERS[ui[1]])
    for (const [, path] of text.matchAll(/(?:from|import)\s*\(?\s*'(\.[^']*)'/g)) {
      const target = posix.normalize(posix.join(posix.dirname(file), path)).match(/^src\/ui\/src\/(\w+)\//)?.[1];
      if (target && target !== ui[1] && UI_LAYERS[target] && !UI_LAYERS[ui[1]].includes(target)) found.layers.push(`${file} -> ${target}`);
    }
  if (/^(src\/ui|site)\//.test(file) && !file.includes('.test.')) {
    const other = file.startsWith('src/ui/') ? 'site/' : 'src/ui/';
    for (const [, path] of text.matchAll(/from '(\.[^']*)'/g))
      if (posix.normalize(posix.join(posix.dirname(file), path)).startsWith(other)) found.layers.push(`${file} -> ${other}`);
  }
}

// clang-format and Prettier put a top-level function's first line and its
// closing brace at the left edge, so no parser is needed.
function checkFunctions(file, lines) {
  const cpp = /\.(cpp|h|mm)$/.test(file);
  const max = cpp ? MAX_FUNCTION.cpp : MAX_FUNCTION.ts;
  let start = -1;
  let name = '';
  lines.forEach((line, i) => {
    if (cpp) {
      const signature = line.match(/^[A-Za-z].*?([~\w:]+)\(/);
      if (/^(namespace|class|struct|enum|union|template|using|#)/.test(line)) name = '';
      else if (signature) name = signature[1];
      if (line === '{' && name) start = i;
    } else {
      const signature = line.match(/^(?:export )?(?:default )?(?:async )?(?:function|const) (\w+).*[({]$|^(?:export )?(?:default )?(?:async )?function (\w+)/);
      if (signature) {
        name = signature[1] ?? signature[2];
        start = i;
      }
    }
    if (start >= 0 && i > start && /^\}(\);?|;)?$/.test(line)) {
      if (i - start + 1 > max) found.functions[`${file}: ${name}`] = i - start + 1;
      start = -1;
    }
    if (cpp && line.startsWith('}')) name = '';
  });
}

const texts = new Map(files.map((f) => [f, read(f)]).filter(([, t]) => t !== null));
for (const [file, text] of texts) {
  const lines = text.replace(/\n$/, '').split('\n');
  checkLayers(file, text);
  if (!file.endsWith('.css') && lines.length > MAX_FILE) found.files[file] = lines.length;
  if (/^(src|site)\//.test(file) && !file.includes('.test.')) checkFunctions(file, lines);
  if (/^src\/ui\/.*\.css$/.test(file) && !/\/src\/(styles|tailwind)\.css$/.test(file)) found.css.push(`${file}: new stylesheet`);
}

// A class in styles.css must belong to a drawing of hardware: the gear, the
// knobs, switches and faders on it, the tuner unit, and the stage they stand on.
const css = texts.get('src/ui/src/styles.css').replace(/\/\*[\s\S]*?\*\//g, '');
const drawings = [...texts]
  .filter(([f]) =>
    /^src\/ui\/src\/(gear\/|components\/(GearArt|Knob|KnobArt|Controls|FitInside|Fader)\.tsx|views\/(TunerView|TunerDisplay|GearView|GearHeader|GearStage|EditOverlay)\.tsx)/.test(
      f,
    ),
  )
  .map(([, t]) => t)
  .join('\n');
const classes = new Set([...css.matchAll(/([^{};]+)\{/g)].flatMap(([, s]) => [...s.matchAll(/\.([a-z][\w-]*)/g)].map((m) => m[1])));
for (const c of classes) {
  const stem = c.replace(/(--|__)[\w-]*$/, '');
  const composed = c.replace(/[^-]+$/, '${'); // finish-${look.finish}
  if (![c, stem, composed].some((name) => drawings.includes(name))) found.css.push(`styles.css: .${c}`);
}
found.layers = [...new Set(found.layers)].sort();
found.css.sort();

const sorted = (o) => Object.fromEntries(Object.entries(o).sort(([a], [b]) => (a < b ? -1 : 1)));
const baseline = JSON.parse(read(BASELINE) ?? 'null');
const problems = [];
if (baseline) {
  for (const l of found.layers) if (!baseline.layers.includes(l)) problems.push(`${l}: this layer may not use that one`);
  for (const c of found.css)
    if (!baseline.css.includes(c)) problems.push(`${c}: style the interface with Tailwind classes; styles.css is for drawings of gear`);
  for (const [f, n] of Object.entries(found.files))
    if (n > (baseline.files[f] ?? MAX_FILE)) problems.push(`${f}: ${n} lines, the limit is ${baseline.files[f] ?? MAX_FILE}`);
  for (const [f, n] of Object.entries(found.functions)) {
    const max = baseline.functions[f] ?? (/\.tsx?:/.test(f) ? MAX_FUNCTION.ts : MAX_FUNCTION.cpp);
    if (n > max) problems.push(`${f}: ${n} lines, the limit is ${max}`);
  }
}
if (problems.length) {
  console.error(problems.map((p) => `  ${p}`).join('\n'));
  console.error(`\n${problems.length} structure problem(s). Split the code or move it to the layer it belongs in.`);
  process.exit(1);
}
const next = JSON.stringify({ layers: found.layers, css: found.css, files: sorted(found.files), functions: sorted(found.functions) }, null, 2) + '\n';
if (process.argv.includes('--update')) writeFileSync(BASELINE, next);
else if (next !== read(BASELINE)) console.log('Structure: better than the baseline. Run scripts/check-structure.mjs --update to keep it that way.');
