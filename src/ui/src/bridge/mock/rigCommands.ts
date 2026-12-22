// Commands that change the rig. Each edit is an undo step.
import { convertChainType } from '../routing';
import type { ChainType } from '../types';
import { type Args, type Commands, commands, emit } from './host';
import {
  capture,
  chainType,
  changed,
  changeTempo,
  gear,
  globals,
  locate,
  makeNode,
  mixer,
  nodes,
  restore,
  rigDoc,
  snapshot,
  tempo,
  zoneOk,
  zoneSpecs,
  zones,
} from './rig';
import { pushSession, record } from './session';

Object.assign(commands, {
  getState: () => ({ ok: true, rig: snapshot(), gear }),
  setParam: (a: Args) => {
    const node = nodes.get(Number(a.node));
    const p = node?.params.find((x) => x.id === a.param);
    if (!node || !p) return { ok: false, error: 'No such parameter' };
    p.value = Math.min(p.max, Math.max(p.min, Number(a.value)));
    return { ok: true };
  },
  setBypass: (a: Args) => {
    const node = nodes.get(Number(a.node));
    if (!node) return { ok: false, error: 'No such block' };
    if (node === mixer) return { ok: false, error: "The mixer can't be bypassed" };
    node.bypass = Boolean(a.bypass);
    emit('values', { nodes: { [String(node.id)]: { bypass: node.bypass } } });
    return { ok: true };
  },
  resetNode: (a: Args) => {
    const node = nodes.get(Number(a.node));
    if (!node) return { ok: false, error: 'No such block' };
    node.params.forEach((p) => (p.value = p.default));
    emit('values', {
      nodes: { [String(node.id)]: { params: Object.fromEntries(node.params.map((p) => [p.id, p.value])) } },
    });
    return { ok: true };
  },
  setGlobal: (a: Args) => {
    const g = globals.find((x) => x.id === a.id);
    if (!g) return { ok: false, error: 'No such parameter' };
    g.value = Number(a.value);
    return { ok: true };
  },
  beginGesture: () => ({ ok: true }),
  endGesture: () => ({ ok: true }),
  browseFile: (a: Args) => {
    const node = nodes.get(Number(a.node));
    if (!node) return { ok: false, error: 'No such block' };
    const name = node.type === 'nam' ? 'Mock Capture' : 'Mock 4x12 IR';
    node.status =
      node.type === 'nam'
        ? { status: 'ready', error: '', file: '/mock/capture.nam', model: { name, architecture: 'WaveNet', sampleRate: 48000 } }
        : { status: 'ready', error: '', file: '/mock/cab.wav', irName: name, irLength: 4800, irSampleRate: 48000, stereo: false };
    emit('values', { nodes: { [String(node.id)]: { status: node.status } } });
    return { ok: true };
  },
  clearFile: (a: Args) => {
    const node = nodes.get(Number(a.node));
    if (!node) return { ok: false, error: 'No such block' };
    node.status = node.type === 'nam' ? { status: 'empty', error: '', file: '', model: null } : { status: 'empty', error: '', file: '', irName: '' };
    emit('values', { nodes: { [String(node.id)]: { status: node.status } } });
    return { ok: true };
  },
  addGear: (a: Args) => {
    const zone = String(a.zone);
    const type = String(a.type);
    const list = zones.get(zone);
    const spec = zoneSpecs.find((z) => z.id === zone);
    if (!list || !spec || !zoneOk(zone, type)) return { ok: false, error: 'That slot does not take this gear' };
    if (list.length >= spec.capacity) return { ok: false, error: 'That slot is full' };
    const node = makeNode(type);
    if (!node) return { ok: false, error: 'Unknown gear' };
    const index = a.index === undefined || Number(a.index) < 0 ? list.length : Number(a.index);
    list.splice(Math.min(index, list.length), 0, node.id);
    changed();
    return { ok: true, node: node.id };
  },
  replaceGear: (a: Args) => {
    const [zone, index] = locate(Number(a.node));
    if (index < 0 || !zoneOk(zone, String(a.type))) return { ok: false, error: 'Cannot swap' };
    const node = makeNode(String(a.type));
    if (!node) return { ok: false, error: 'Unknown gear' };
    nodes.delete(Number(a.node));
    zones.get(zone)![index] = node.id;
    changed();
    return { ok: true, node: node.id };
  },
  removeGear: (a: Args) => {
    const [zone, index] = locate(Number(a.node));
    if (index < 0) return { ok: false, error: 'No such block' };
    zones.get(zone)!.splice(index, 1);
    nodes.delete(Number(a.node));
    changed();
    return { ok: true };
  },
  setChainType: (a: Args) => {
    const type = String(a.type) as ChainType;
    if (!['single', 'split2', 'split3', 'parallel'].includes(type)) return { ok: false, error: 'Unknown chain type' };
    if (type !== chainType) restore(convertChainType(rigDoc(), type));
    return { ok: true };
  },
  moveGear: (a: Args) => {
    const id = Number(a.node);
    const [from, fromIndex] = locate(id);
    const to = String(a.zone);
    const node = nodes.get(id);
    const spec = zoneSpecs.find((z) => z.id === to);
    if (fromIndex < 0 || !node || !spec || !zoneOk(to, node.type)) return { ok: false, error: 'Cannot move there' };
    const target = zones.get(to)!;
    if (from !== to && target.length >= spec.capacity) return { ok: false, error: 'That slot is full' };
    zones.get(from)!.splice(fromIndex, 1);
    let index = a.index === undefined || Number(a.index) < 0 ? target.length : Number(a.index);
    if (from === to && index > fromIndex) index--;
    target.splice(Math.min(index, target.length), 0, id);
    changed();
    return { ok: true };
  },
} satisfies Commands);

// Every rig edit records an undo step; a failed one doesn't.
const edits: Record<string, (a: Record<string, unknown>) => [string, string]> = {
  setParam: (a) => {
    const p = nodes.get(Number(a.node))?.params.find((x) => x.id === a.param);
    // A mic's cone, offset and height move together (ParamSpec::editGroup).
    const mic = /^(mic\d)\.(cone|x|y)$/.exec(String(a.param));
    if (mic) return [`param:${String(a.node)}:${mic[1]}.position`, `Mic ${mic[1]!.slice(3)} Position`];
    return [`param:${String(a.node)}:${String(a.param)}`, p?.name ?? 'Edit'];
  },
  setBypass: () => ['', 'Bypass'],
  resetNode: () => ['', 'Reset'],
  browseFile: () => ['', 'Load file'],
  clearFile: () => ['', 'Clear file'],
  addGear: () => ['', 'Add gear'],
  replaceGear: () => ['', 'Swap gear'],
  removeGear: () => ['', 'Remove gear'],
  moveGear: () => ['', 'Move gear'],
  setChainType: () => ['', 'Chain type'],
};
for (const [name, describe] of Object.entries(edits)) {
  const run = commands[name]!;
  commands[name] = (a) => {
    const before = capture();
    const [key, label] = describe(a);
    const r = run(a);
    if (r.ok) {
      record(before, key, label);
      pushSession();
    }
    return r;
  };
}

commands.diAutoAlign = () => {
  const p = mixer.params.find((x) => x.id === 'di.delay');
  if (!p) return { ok: false, error: 'No DI' };
  p.value = 1.3;
  emit('values', { nodes: { [String(mixer.id)]: { params: { 'di.delay': p.value } } } });
  return { ok: true, delay: p.value };
};

commands.setTempo = (a) => {
  changeTempo(Number(a.bpm) || tempo);
  return { ok: true, tempo };
};

let taps: number[] = [];
commands.tapTempo = () => {
  const now = performance.now();
  if (taps.length && now - taps[taps.length - 1]! > 2000) taps = [];
  taps = [...taps, now].slice(-6);
  if (taps.length >= 4) {
    changeTempo((60000 * (taps.length - 1)) / (taps[taps.length - 1]! - taps[0]!));
  }
  return { ok: true, tempo };
};
