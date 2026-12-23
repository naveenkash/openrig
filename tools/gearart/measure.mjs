#!/usr/bin/env node
// Reads where everything is on every faceplate off the interface itself, into
// geometry.json, so the pictures are modelled round the controls that lie on
// them. Opens src/ui/gallery.html in headless Chrome.
import { spawn } from 'node:child_process';
import { mkdtempSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const here = dirname(fileURLToPath(import.meta.url));
const PAGE_PORT = 5414;
const CHROME_PORT = 9345;
const chrome = process.env.CHROME ?? '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome';

// Runs in the page: each part's box, from its unit's top left corner.
function measure() {
  const round = (v) => Math.round(v * 10) / 10;
  const units = {};
  for (const holder of document.querySelectorAll('[data-gear]')) {
    const unit = holder.firstElementChild;
    const origin = unit.getBoundingClientRect();
    const box = (el) => {
      const r = el.getBoundingClientRect();
      return [r.x - origin.x, r.y - origin.y, r.width, r.height].map(round);
    };
    const one = (selector) => {
      const el = unit.matches(selector) ? unit : unit.querySelector(selector);
      return el ? box(el) : undefined;
    };
    units[holder.dataset.gear] = {
      size: box(unit),
      box: one('.amp-head__box, .cab-box'),
      front: one('.amp-head__front, .cab-box__front'),
      grille: one('.amp-head__grille, .cab-box__grille'),
      panel: one('.amp-panel'),
      strip: one('.capture-strip'),
      jacks: [...unit.querySelectorAll('.jack')].map(box),
      body: one('.module__body'),
      rocker: one('.pedal-rocker__body'),
      treadle: one('.treadle'),
    };
  }
  return units;
}

const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms));
async function retry(what, attempt) {
  for (let i = 0; i < 60; i++) {
    const got = await attempt().catch(() => null);
    if (got) return got;
    await sleep(250);
  }
  throw new Error(`${what} didn't answer`);
}

const programs = [
  spawn('npx', ['vite', '--port', String(PAGE_PORT), '--strictPort'], { cwd: join(here, '../../src/ui'), stdio: 'ignore', detached: true }),
  spawn(chrome, ['--headless=new', `--remote-debugging-port=${CHROME_PORT}`, `--user-data-dir=${mkdtempSync(join(tmpdir(), 'gearart-'))}`, 'about:blank'], {
    stdio: 'ignore',
    detached: true,
  }),
];
try {
  await retry('The interface (Vite runs one server per project: stop any other first)', async () => (await fetch(`http://localhost:${PAGE_PORT}/gallery.html`)).ok);
  const tab = await retry('Chrome', async () => (await fetch(`http://127.0.0.1:${CHROME_PORT}/json/new?http://localhost:${PAGE_PORT}/gallery.html`, { method: 'PUT' })).json());
  const socket = new WebSocket(tab.webSocketDebuggerUrl);
  await new Promise((resolve) => (socket.onopen = resolve));
  let id = 0;
  const evaluate = (expression) =>
    new Promise((resolve) => {
      const mine = ++id;
      socket.addEventListener('message', function listen(event) {
        const message = JSON.parse(event.data);
        if (message.id !== mine) return;
        socket.removeEventListener('message', listen);
        resolve(message.result?.result?.value);
      });
      socket.send(JSON.stringify({ id: mine, method: 'Runtime.evaluate', params: { expression, returnByValue: true, awaitPromise: true } }));
    });
  await retry('The gallery', () => evaluate(`document.querySelectorAll('[data-gear]').length`));
  await evaluate('document.fonts.ready.then(() => true)');
  await sleep(500);
  const units = await evaluate(`(${measure})()`);
  const lines = Object.entries(units).map(([type, unit]) => `  ${JSON.stringify(type)}: ${JSON.stringify(unit)}`);
  writeFileSync(join(here, 'geometry.json'), `{\n${lines.join(',\n')}\n}\n`);
  console.log(`Measured ${lines.length} units`);
} finally {
  // Each with the programs it started; one may have gone already.
  for (const program of programs) {
    try {
      process.kill(-program.pid);
    } catch {}
  }
}
