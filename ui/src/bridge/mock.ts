// A stand-in for the C++ backend so the UI runs in a plain browser
// (`npm run dev`). It mirrors src/app/UiController.cpp closely enough to
// design and test the UI; it makes no sound.
import catalog from './catalog.json';
import type { Backend } from './backend';
import { MIXER_ID, branchesOf, convertChainType, mixerParams, zonesFor, type RigDoc } from './routing';
import type {
  Category,
  ChainType,
  CommandResult,
  GearInfo,
  LoopTrack,
  LooperStatus,
  LiveModeName,
  LiveState,
  RecClip,
  RecProject,
  RecorderStatus,
  MidiBinding,
  MidiState,
  NodeInfo,
  ParamInfo,
  PresetInfo,
  PresetSummary,
  RigSnapshot,
  Session,
  TunerSettings,
  ZoneRole,
} from './types';

// The preset file format (src/presets/Preset.h).
interface PresetDoc extends Partial<PresetInfo> {
  format?: string;
  schemaVersion?: number;
  rig: RigDoc;
}

// The same factory presets the plugin compiles in.
const factoryFiles = import.meta.glob<{ default: PresetDoc }>('../../../assets/presets/factory/*.json', { eager: true });
const factory: Record<string, PresetDoc> = Object.fromEntries(
  Object.entries(factoryFiles).map(([path, mod]) => [
    `factory/${path
      .split('/')
      .pop()!
      .replace(/\.json$/, '')}`,
    mod.default,
  ]),
);

const infoOf = (doc: Partial<PresetInfo>): PresetInfo => ({
  name: doc.name ?? '',
  author: doc.author ?? '',
  description: doc.description ?? '',
  tags: {
    instrument: doc.tags?.instrument ?? '',
    style: doc.tags?.style ?? [],
    character: doc.tags?.character ?? [],
    other: doc.tags?.other ?? [],
  },
});

type CatalogEntry = GearInfo & { params: Omit<ParamInfo, 'value'>[] };
const gear = catalog as unknown as CatalogEntry[];

function accepts(role: ZoneRole, stage: string, category: Category): boolean {
  if (role === 'amp') return category === 'amp' || category === 'capture';
  if (role === 'cab') return category === 'cab';
  if (stage === 'di' && category === 'capture') return false;
  return category !== 'amp' && category !== 'cab';
}

export function createMockBackend(): Backend {
  const listeners = new Map<string, Set<(payload: unknown) => void>>();
  let nextId = 1;
  let revision = 1;
  const nodes = new Map<number, NodeInfo>();
  let chainType: ChainType = 'single';
  let zoneSpecs = zonesFor(chainType);
  const zones = new Map<string, number[]>(zoneSpecs.map((z) => [z.id, []]));
  // The mixer: a node outside the zones, as in Rig.
  const mixer: NodeInfo = {
    id: MIXER_ID,
    type: 'sys.mixer',
    name: 'Mixer',
    category: 'utility',
    group: 'System',
    bypass: false,
    params: mixerParams(),
    status: {},
  };
  nodes.set(MIXER_ID, mixer);
  const globals = [
    { id: 'global.inputTrim', name: 'Input Trim', min: -24, max: 24, default: 0, value: 0, unit: 'dB' },
    { id: 'global.outputLevel', name: 'Output Level', min: -60, max: 12, default: 0, value: 0, unit: 'dB' },
    { id: 'global.tuner', name: 'Tuner', min: 0, max: 1, default: 0, value: 0, unit: '' },
    { id: 'global.tunerMute', name: 'Tuner Mute', min: 0, max: 1, default: 1, value: 1, unit: '' },
  ];
  let tunerWatched = false;

  const emit = (event: string, payload: unknown) => listeners.get(event)?.forEach((fn) => fn(payload));

  const makeNode = (type: string): NodeInfo | null => {
    const g = gear.find((x) => x.type === type);
    if (!g) return null;
    const node: NodeInfo = {
      id: nextId++,
      type: g.type,
      name: g.name,
      category: g.category,
      group: g.group,
      bypass: false,
      params: g.params.map((p) => ({ ...p, value: p.default })),
      status: { ...(g.traits ?? {}) },
    };
    nodes.set(node.id, node);
    return node;
  };

  const snapshot = (): RigSnapshot => ({
    revision,
    chainType,
    zones: zoneSpecs.map((z) => ({ ...z, nodes: [...(zones.get(z.id) ?? [])] })),
    mixer: { id: MIXER_ID, type: mixer.type },
    nodes: Object.fromEntries([...nodes.values()].map((n) => [String(n.id), structuredClone(n)])),
    globals: structuredClone(globals),
    latency: 0,
    tempo,
    sampleRate: 48000,
    isStandalone: true,
    session: sessionJson(),
  });

  const changed = () => {
    revision++;
    emit('rig', snapshot());
  };

  const locate = (id: number): [string, number] => {
    for (const [zone, list] of zones) {
      const i = list.indexOf(id);
      if (i >= 0) return [zone, i];
    }
    return ['', -1];
  };

  const zoneOk = (zone: string, type: string) => {
    const spec = zoneSpecs.find((z) => z.id === zone);
    const g = gear.find((x) => x.type === type);
    return !!spec && !!g && accepts(spec.role, spec.stage, g.category);
  };

  // A default rig like the plugin's: a crunch amp into a 4x12, plus a few stomps.
  for (const [zone, type] of [
    ['b0.amp', 'amp.amberline'],
    ['b0.cab', 'cab.vintage412'],
  ] as const) {
    const n = makeNode(type);
    if (n) zones.get(zone)!.push(n.id);
  }
  for (const g of gear.filter((x) => x.category === 'stomp').slice(0, 4)) {
    const n = makeNode(g.type);
    if (n) zones.get('pre')!.push(n.id);
  }

  // Fake meters so the UI looks alive, and a guitarist tuning up: each
  // string starts out flat or sharp and is brought into tune.
  let t = 0;
  const strings: [string, number, number][] = [
    ['E', 2, 82.41],
    ['A', 2, 110.0],
    ['D', 3, 146.83],
    ['G', 3, 196.0],
    ['B', 3, 246.94],
    ['E', 4, 329.63],
  ];
  // Tempo and the looper (F21): a simulation good enough to design with.
  let tempo = 120;
  let taps: number[] = [];
  let looperOn = false;
  const looper: LooperStatus = {
    ready: true,
    tracks: [0, 1].map(() => ({
      state: 'empty',
      mode: 'recOdPlay',
      length: 0,
      position: 0,
      canUndo: false,
      canRedo: false,
      stopPending: false,
      peak: 0,
      volume: 1,
    })) as [LoopTrack, LoopTrack],
    cycle: 0,
    beat: -1,
    beatCount: 0,
    countIn: 0,
    loopBpm: 0,
    maxSeconds: 180,
    master: 1,
    stopMode: 'atEnd',
    metronome: false,
    metronomeMute: false,
    metronomeVolume: 0.5,
    countInBars: 1,
    beatsPerBar: 4,
  };
  let looperClock = 0;
  let countInLeft = 0;
  let countInTrack = -1;
  const tickLooper = (dt: number) => {
    looperClock += dt;
    const beat = 60 / (looper.loopBpm || tempo);
    if (looper.metronome) {
      const b = Math.floor(looperClock / beat);
      if (b !== looper.beatCount) {
        looper.beatCount = b;
        looper.beat = b % looper.beatsPerBar;
      }
    } else looper.beat = -1;
    if (countInTrack >= 0) {
      countInLeft -= dt;
      looper.countIn = Math.max(0, Math.ceil(countInLeft / beat));
      if (countInLeft <= 0) {
        looper.tracks[countInTrack]!.state = 'recording';
        looper.tracks[countInTrack]!.length = 0;
        countInTrack = -1;
        looper.countIn = 0;
      }
    }
    for (const t of looper.tracks) {
      if (t.state === 'recording') {
        t.length += dt;
        t.position = t.length;
        t.peak = 0.3 + Math.random() * 0.3;
      } else if (t.state === 'playing' || t.state === 'overdubbing') {
        const before = t.position;
        t.position = (t.position + dt) % t.length;
        if (t.stopPending && t.position < before) {
          t.state = 'stopped';
          t.stopPending = false;
        }
        t.peak = (t.state === 'overdubbing' ? 0.5 : 0.35) * (0.6 + 0.4 * Math.abs(Math.sin(looperClock * 7))) * t.volume;
      } else t.peak = 0;
    }
  };
  const closeLoop = (k: number) => {
    const t = looper.tracks[k]!;
    const other = looper.tracks[1 - k]!;
    if (other.length > 0 && looper.cycle > 0 && other.state !== 'empty' && other.state !== 'recording') {
      t.length = Math.max(1, Math.round(t.length / looper.cycle)) * looper.cycle;
    } else if (looper.metronome) {
      const beat = 60 / tempo;
      t.length = Math.max(1, Math.round(t.length / beat)) * beat;
      looper.loopBpm = tempo;
    }
    if (looper.cycle === 0) looper.cycle = t.length;
    t.position = 0;
    t.canUndo = true;
    t.canRedo = false;
    t.state = t.mode === 'recOdPlay' ? 'overdubbing' : 'playing';
  };
  const looperPress = (k: number) => {
    const t = looper.tracks[k]!;
    switch (t.state) {
      case 'empty':
        if (looper.metronome && looper.countInBars > 0 && looper.cycle === 0) {
          t.state = 'countIn';
          countInTrack = k;
          countInLeft = looper.countInBars * looper.beatsPerBar * (60 / tempo);
          looperClock = 0;
        } else {
          t.state = 'recording';
          t.length = 0;
        }
        break;
      case 'countIn':
        t.state = 'empty';
        countInTrack = -1;
        break;
      case 'recording':
        closeLoop(k);
        break;
      case 'overdubbing':
        t.state = 'playing';
        break;
      case 'playing':
        t.state = 'overdubbing';
        t.canUndo = true;
        t.canRedo = false;
        break;
      case 'stopped':
        t.state = 'playing';
        t.position = 0;
        break;
    }
  };
  const looperStop = (k: number) => {
    const t = looper.tracks[k]!;
    if (t.state === 'recording') closeLoop(k);
    if (t.state === 'overdubbing') t.state = 'playing';
    if (t.state === 'playing') {
      if (looper.stopMode === 'sudden') t.state = 'stopped';
      else t.stopPending = true;
    }
    if (t.state === 'countIn') looperPress(k);
  };
  const looperClear = (k: number) => {
    const t = looper.tracks[k]!;
    Object.assign(t, { state: 'empty', length: 0, position: 0, canUndo: false, canRedo: false, stopPending: false });
    if (looper.tracks.every((x) => x.state === 'empty')) {
      looper.cycle = 0;
      looper.loopBpm = 0;
    }
  };

  // MIDI (F24): bindings, learn and a pretend controller.
  let midiCount = 0;
  let strobePhase = 0;
  const midiState: MidiState = {
    global: [],
    preset: [],
    programs: { '0': 'factory/amber-crunch' },
    programChannel: 0,
    learning: false,
    automation: [],
    // The preview is the standalone app; "?plugin" shows it as a plugin would look.
    hosted: window.location.search.includes('plugin'),
    live: {
      switches: [80, 81, 82, 83].map((number) => ({ kind: 'cc' as const, number })),
      channel: 0,
      momentary: true,
      holds: true,
      holdMs: 600,
      expressionCc: 11,
      expressionMin: 0,
      expressionMax: 127,
      expressionTarget: 'auto',
    },
  };
  let learnTimer = 0;
  let tunerSettings: TunerSettings = { reference: 440, transpose: 0, temperament: 0, root: 0 };
  setInterval(() => {
    t += 1;
    if (t % 47 === 0 || (t % 47 < 4 && t % 2 === 0)) midiCount += 1; // a controller that's occasionally touched
    const level = 0.25 + 0.2 * Math.abs(Math.sin(t / 9));
    const tunerOn = (globals.find((g) => g.id === 'global.tuner')?.value ?? 0) >= 0.5;
    const muted = tunerOn && (globals.find((g) => g.id === 'global.tunerMute')?.value ?? 0) >= 0.5;
    const out = muted ? 0 : 1;
    const payload: Record<string, unknown> = { in: [level, level * 0.95], out: [level * 0.8 * out, level * 0.78 * out] };
    // Mixer strips, after level and mute, roughly as the engine's.
    payload.mixer = ['a', 'b', 'c', 'di'].map((k, i) => {
      const p = (id: string) => mixer.params.find((x) => x.id === `${k}.${id}`)?.value ?? 0;
      const live = i < branchesOf(chainType) || (k === 'di' && zoneSpecs.some((z) => z.id === 'di'));
      return live && p('mute') < 0.5 && p('level') > -59.9 ? level * 0.8 * 10 ** (p('level') / 20) * out : 0;
    });
    // Cab rooms: each channel's share of the cab's output, as the engine's.
    const cabs: Record<string, number[]> = {};
    for (const n of nodes.values()) {
      const v = (id: string) => n.params.find((x) => x.id === id)?.value ?? 0;
      if (n.category !== 'cab' || !n.params.some((x) => x.id === 'mic1.level') || n.bypass) continue;
      const keys = ['mic1', 'mic2', 'room'];
      const anySolo = keys.some((k) => v(`${k}.solo`) >= 0.5);
      const gains = keys.map((k) =>
        v(`${k}.mute`) < 0.5 && v(`${k}.level`) > -59.9 && (!anySolo || v(`${k}.solo`) >= 0.5) ? 10 ** (v(`${k}.level`) / 20) : 0,
      );
      const total = Math.hypot(...gains);
      cabs[String(n.id)] = gains.map((g) => (total > 0 ? (level * 0.8 * out * g) / total : 0));
    }
    payload.cabs = cabs;
    if (tunerOn || tunerWatched) {
      const phase = (t % 150) / 150; // 5 s per string
      const [note, octave, hz] = strings[Math.floor(t / 150) % strings.length]!;
      const start = Math.floor(t / 150) % 2 ? 34 : -41;
      const pitched = phase > 0.06 && phase < 0.94;
      const cents = start * Math.max(0, 1 - phase * 1.6) + 0.6 * Math.sin(t / 3);
      payload.tuner = {
        on: tunerOn,
        mute: muted,
        active: true,
        pitched,
        level,
        ...(pitched ? { note, octave, cents, hz: hz * 2 ** (cents / 1200), target: hz * (tunerSettings.reference / 440), strobe: strobeFor(cents) } : {}),
      };
    }
    payload.midi = midiCount;
    if (looperOn) {
      tickLooper(0.033);
      payload.looper = structuredClone(looper);
    }
    if (recOn) {
      recTick(0.033);
      payload.recorder = structuredClone(recStatus);
    }
    if (liveOn) {
      const sweep = liveCalibrating ? Math.round(63.5 + 57 * Math.sin(t / 7)) : -1;
      payload.live = { down: [false, false, false, false], expression: sweep };
      liveSync();
    }
    emit('meters', payload);
  }, 33);

  // The strobe pattern: a guitar-ish wave that drifts by how far off it is.
  function strobeFor(cents: number) {
    strobePhase = (strobePhase + cents * 0.0009 + 4) % 2;
    return Array.from({ length: 64 }, (_, i) => {
      const x = (i / 32 + strobePhase) * Math.PI * 2;
      return Math.round((0.72 * Math.sin(x) + 0.28 * Math.sin(2 * x + 0.6)) * 1000) / 1000;
    });
  }

  const commands: Record<string, (a: Record<string, unknown>) => CommandResult> = {
    getState: () => ({ ok: true, rig: snapshot(), gear }),
    setParam: (a) => {
      const node = nodes.get(Number(a.node));
      const p = node?.params.find((x) => x.id === a.param);
      if (!node || !p) return { ok: false, error: 'No such parameter' };
      p.value = Math.min(p.max, Math.max(p.min, Number(a.value)));
      return { ok: true };
    },
    setBypass: (a) => {
      const node = nodes.get(Number(a.node));
      if (!node) return { ok: false, error: 'No such block' };
      if (node === mixer) return { ok: false, error: "The mixer can't be bypassed" };
      node.bypass = Boolean(a.bypass);
      emit('values', { nodes: { [String(node.id)]: { bypass: node.bypass } } });
      return { ok: true };
    },
    resetNode: (a) => {
      const node = nodes.get(Number(a.node));
      if (!node) return { ok: false, error: 'No such block' };
      node.params.forEach((p) => (p.value = p.default));
      emit('values', {
        nodes: { [String(node.id)]: { params: Object.fromEntries(node.params.map((p) => [p.id, p.value])) } },
      });
      return { ok: true };
    },
    setGlobal: (a) => {
      const g = globals.find((x) => x.id === a.id);
      if (!g) return { ok: false, error: 'No such parameter' };
      g.value = Number(a.value);
      return { ok: true };
    },
    beginGesture: () => ({ ok: true }),
    endGesture: () => ({ ok: true }),
    browseFile: (a) => {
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
    clearFile: (a) => {
      const node = nodes.get(Number(a.node));
      if (!node) return { ok: false, error: 'No such block' };
      node.status = node.type === 'nam' ? { status: 'empty', error: '', file: '', model: null } : { status: 'empty', error: '', file: '', irName: '' };
      emit('values', { nodes: { [String(node.id)]: { status: node.status } } });
      return { ok: true };
    },
    addGear: (a) => {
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
    replaceGear: (a) => {
      const [zone, index] = locate(Number(a.node));
      if (index < 0 || !zoneOk(zone, String(a.type))) return { ok: false, error: 'Cannot swap' };
      const node = makeNode(String(a.type));
      if (!node) return { ok: false, error: 'Unknown gear' };
      nodes.delete(Number(a.node));
      zones.get(zone)![index] = node.id;
      changed();
      return { ok: true, node: node.id };
    },
    removeGear: (a) => {
      const [zone, index] = locate(Number(a.node));
      if (index < 0) return { ok: false, error: 'No such block' };
      zones.get(zone)!.splice(index, 1);
      nodes.delete(Number(a.node));
      changed();
      return { ok: true };
    },
    setChainType: (a) => {
      const type = String(a.type) as ChainType;
      if (!['single', 'split2', 'split3', 'parallel'].includes(type)) return { ok: false, error: 'Unknown chain type' };
      if (type !== chainType) restore(convertChainType(rigDoc(), type));
      return { ok: true };
    },
    moveGear: (a) => {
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
  };

  // ---- presets, A/B and undo, as in OpenRigProcessor

  const userPresets = (): Record<string, PresetDoc> => JSON.parse(localStorage.getItem('openrig.presets') ?? '{}');
  const storeUserPresets = (all: Record<string, PresetDoc>) => localStorage.setItem('openrig.presets', JSON.stringify(all));
  const readPreset = (id: string): PresetDoc | undefined => factory[id] ?? userPresets()[id];

  let preset = { id: '', info: infoOf({ name: 'Default Rig' }), modified: false };
  let abActive: 0 | 1 = 0;
  let abSlots: [RigDoc | null, RigDoc | null] = [null, null];
  interface Step {
    rig: RigDoc;
    ab: 0 | 1;
    slots: [RigDoc | null, RigDoc | null];
    label: string;
  }
  const undoStack: Step[] = [];
  const redoStack: Step[] = [];
  let lastKey = '';
  let lastMs = -1e9;

  // The preview has no translator for other programs' racks; "?importReport"
  // in the address shows what the report looks like.
  if (window.location.search.includes('importReport')) window.setTimeout(() => emit('values', { session: { imported: sampleImportReport } }), 300);

  function sessionJson(): Session {
    return {
      preset: { id: preset.id, name: preset.info.name, modified: preset.modified, info: structuredClone(preset.info) },
      ab: abActive,
      undo: { can: undoStack.length > 0, label: undoStack.at(-1)?.label ?? '' },
      redo: { can: redoStack.length > 0, label: redoStack.at(-1)?.label ?? '' },
      error: '',
      imported: { name: '', lines: [] },
    };
  }
  const pushSession = () => emit('values', { session: sessionJson() });

  const rigDoc = (): RigDoc => ({
    chainType,
    mixer: { params: Object.fromEntries(mixer.params.map((p) => [p.id, p.value])) },
    zones: Object.fromEntries(
      [...zones]
        .filter(([, list]) => list.length > 0)
        .map(([zone, list]) => [
          zone,
          list.map((id) => {
            const n = nodes.get(id)!;
            return { type: n.type, id: n.id, bypass: n.bypass, params: Object.fromEntries(n.params.map((p) => [p.id, p.value])) };
          }),
        ]),
    ),
  });

  const applyMixer = (doc: RigDoc) => {
    for (const p of mixer.params) p.value = doc.mixer?.params?.[p.id] ?? p.default;
  };

  const sameStructure = (doc: RigDoc) =>
    (doc.chainType ?? 'single') === chainType &&
    zoneSpecs.every((z) => {
      const live = zones.get(z.id) ?? [];
      const saved = doc.zones[z.id] ?? [];
      return live.length === saved.length && saved.every((b, i) => b.id === live[i] && nodes.get(live[i]!)?.type === b.type);
    });

  const restore = (doc: RigDoc) => {
    if (sameStructure(doc)) {
      const changes: Record<string, { bypass?: boolean; params?: Record<string, number> }> = {};
      for (const list of Object.values(doc.zones))
        for (const b of list) {
          const n = nodes.get(b.id!)!;
          n.bypass = b.bypass ?? false;
          for (const p of n.params) if (b.params && p.id in b.params) p.value = b.params[p.id]!;
          changes[String(n.id)] = { bypass: n.bypass, params: Object.fromEntries(n.params.map((p) => [p.id, p.value])) };
        }
      applyMixer(doc);
      changes[String(MIXER_ID)] = { params: Object.fromEntries(mixer.params.map((p) => [p.id, p.value])) };
      emit('values', { nodes: changes });
      return;
    }
    nodes.clear();
    nodes.set(MIXER_ID, mixer);
    applyMixer(doc);
    chainType = (doc.chainType as ChainType) ?? 'single';
    zoneSpecs = zonesFor(chainType);
    zones.clear();
    for (const z of zoneSpecs) zones.set(z.id, []);
    const used = new Set<number>();
    for (const [zone, list] of Object.entries(doc.zones)) {
      if (!zones.has(zone)) continue;
      for (const b of list) {
        const n = makeNode(b.type);
        if (!n) continue;
        if (b.id && b.id !== MIXER_ID && !used.has(b.id)) {
          nodes.delete(n.id);
          n.id = b.id;
          nodes.set(n.id, n);
        }
        used.add(n.id);
        n.bypass = b.bypass ?? false;
        for (const p of n.params) if (b.params && p.id in b.params) p.value = b.params[p.id]!;
        zones.get(zone)!.push(n.id);
      }
    }
    nextId = Math.max(nextId, ...[...nodes.keys()].filter((id) => id !== MIXER_ID).map((id) => id + 1));
    changed();
  };

  const capture = (): Omit<Step, 'label'> => ({ rig: rigDoc(), ab: abActive, slots: structuredClone(abSlots) });
  const record = (before: Omit<Step, 'label'>, key: string, label: string) => {
    const now = performance.now();
    const merge = key !== '' && key === lastKey && now - lastMs < 1500 && undoStack.length > 0;
    lastKey = key;
    lastMs = now;
    redoStack.length = 0;
    if (!merge) undoStack.push({ ...before, label });
    if (undoStack.length > 100) undoStack.shift();
    preset.modified = true;
  };
  const apply = (step: Omit<Step, 'label'>) => {
    restore(step.rig);
    abActive = step.ab;
    abSlots = step.slots;
  };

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

  const summaries = (): PresetSummary[] => {
    const toSummary = (id: string, doc: PresetDoc, isFactory: boolean): PresetSummary => ({
      ...infoOf(doc),
      id,
      factory: isFactory,
      gear: [
        ...new Set(
          Object.values(doc.rig.zones)
            .flat()
            .map((b) => gear.find((g) => g.type === b.type)?.name)
            .filter((n): n is string => !!n),
        ),
      ],
    });
    const byName = (a: PresetSummary, b: PresetSummary) => a.name.localeCompare(b.name, undefined, { numeric: true });
    return [
      ...Object.entries(factory)
        .map(([id, d]) => toSummary(id, d, true))
        .sort(byName),
      ...Object.entries(userPresets())
        .map(([id, d]) => toSummary(id, d, false))
        .sort(byName),
    ];
  };

  const load = (id: string, doc: PresetDoc) => {
    const before = capture();
    restore(doc.rig);
    record(before, '', `Load ${doc.name ?? ''}`);
    preset = { id, info: infoOf(doc), modified: false };
    abActive = 0;
    abSlots = [null, null];
    pushSession();
  };

  commands.listPresets = () => ({
    ok: true,
    presets: summaries(),
    vocabulary: {
      instrument: ['Guitar', 'Bass'],
      style: ['Rock', 'Blues', 'Metal', 'Pop', 'Funk', 'Country', 'Jazz', 'Indie', 'Ambient', 'Punk', 'Fusion'],
      character: ['Clean', 'Crunch', 'Overdrive', 'High Gain', 'Lead', 'Rhythm', 'Ambient', 'Modulated', 'Vintage', 'Modern'],
    },
  });
  commands.loadPreset = (a) => {
    const id = String(a.id);
    const doc = readPreset(id);
    if (!doc) return { ok: false, error: 'No such preset' };
    load(id, doc);
    return { ok: true };
  };
  commands.savePreset = (a) => {
    const info = infoOf((a.info ?? {}) as Partial<PresetInfo>);
    info.name = info.name.trim();
    if (!info.name) return { ok: false, error: 'Give the preset a name' };
    const all = userPresets();
    const overwrite = Boolean(a.overwrite) && preset.id.startsWith('user/') ? preset.id : '';
    if (overwrite) delete all[overwrite];
    let id = `user/${info.name}`;
    for (let n = 2; id in all; n++) id = `user/${info.name} ${n}`;
    all[id] = { format: 'openrig-preset', schemaVersion: 1, ...info, rig: rigDoc() };
    storeUserPresets(all);
    preset = { id, info, modified: false };
    pushSession();
    return { ok: true, id };
  };
  commands.deletePreset = (a) => {
    const id = String(a.id);
    if (!id.startsWith('user/')) return { ok: false, error: "Factory presets can't be deleted" };
    const all = userPresets();
    if (!(id in all)) return { ok: false, error: 'No such preset' };
    delete all[id];
    storeUserPresets(all);
    if (id === preset.id) {
      preset.modified = true;
      pushSession();
    }
    return { ok: true };
  };
  commands.exportPreset = () => {
    const doc = { format: 'openrig-preset', schemaVersion: 1, ...preset.info, rig: rigDoc() };
    const url = URL.createObjectURL(new Blob([JSON.stringify(doc, null, 2)], { type: 'application/json' }));
    const link = Object.assign(document.createElement('a'), { href: url, download: `${preset.info.name || 'OpenRig Preset'}.openrig` });
    link.click();
    URL.revokeObjectURL(url);
    return { ok: true };
  };
  commands.importPreset = () => {
    const input = Object.assign(document.createElement('input'), { type: 'file', accept: '.openrig,.json,.ngrr,.at5p' });
    input.onchange = async () => {
      const file = input.files?.[0];
      if (!file) return;
      if (/\.(ngrr|at5p)$/i.test(file.name)) {
        emit('values', { session: { error: 'Presets from other programs are translated by the app itself, not by this browser preview.' } });
        return;
      }
      const doc = JSON.parse(await file.text()) as PresetDoc;
      const info = infoOf({ ...doc, name: doc.name || file.name.replace(/\.[^.]+$/, '') });
      const all = userPresets();
      let id = `user/${info.name}`;
      for (let n = 2; id in all; n++) id = `user/${info.name} ${n}`;
      all[id] = { ...doc, ...info };
      storeUserPresets(all);
      load(id, all[id]!);
    };
    input.click();
    return { ok: true };
  };
  commands.undo = () => {
    const step = undoStack.pop();
    if (!step) return { ok: false, error: 'Nothing to undo' };
    redoStack.push({ ...capture(), label: step.label });
    apply(step);
    lastKey = '';
    preset.modified = true;
    pushSession();
    return { ok: true };
  };
  commands.redo = () => {
    const step = redoStack.pop();
    if (!step) return { ok: false, error: 'Nothing to redo' };
    undoStack.push({ ...capture(), label: step.label });
    apply(step);
    lastKey = '';
    preset.modified = true;
    pushSession();
    return { ok: true };
  };
  commands.setTunerView = (a) => {
    tunerWatched = Boolean(a.open);
    return { ok: true };
  };
  commands.setTempo = (a) => {
    tempo = Math.min(300, Math.max(40, Number(a.bpm) || tempo));
    emit('values', { tempo });
    return { ok: true, tempo };
  };
  commands.tapTempo = () => {
    const now = performance.now();
    if (taps.length && now - taps[taps.length - 1]! > 2000) taps = [];
    taps = [...taps, now].slice(-6);
    if (taps.length >= 4) {
      tempo = Math.min(300, Math.max(40, (60000 * (taps.length - 1)) / (taps[taps.length - 1]! - taps[0]!)));
      emit('values', { tempo });
    }
    return { ok: true, tempo };
  };
  commands.looperEnable = () => {
    looperOn = true;
    const saved = JSON.parse(localStorage.getItem('openrig.settings') ?? '{}').looper ?? {};
    commands.setLooper!(saved);
    return { ok: true, looper: structuredClone(looper) };
  };
  commands.looper = (a) => {
    const k = Number(a.track) === 1 ? 1 : 0;
    switch (a.op) {
      case 'press':
        looperPress(k);
        break;
      case 'stop':
        looperStop(k);
        break;
      case 'undo': {
        const t = looper.tracks[k]!;
        if (t.state === 'recording' || t.state === 'countIn') looperClear(k);
        else if (t.canUndo) {
          t.canUndo = false;
          t.canRedo = true;
          if (t.state === 'overdubbing') t.state = 'playing';
        }
        break;
      }
      case 'redo': {
        const t = looper.tracks[k]!;
        if (t.canRedo) {
          t.canRedo = false;
          t.canUndo = true;
        }
        break;
      }
      case 'clear':
        looperClear(k);
        break;
      case 'clearAll':
        looperClear(0);
        looperClear(1);
        break;
      case 'playAll':
        for (const t of looper.tracks) if (t.state === 'stopped') Object.assign(t, { state: 'playing', position: 0 });
        break;
      case 'stopAll':
        looperStop(0);
        looperStop(1);
        break;
      case 'playStop':
        if (looper.tracks.some((t) => ['playing', 'overdubbing', 'recording'].includes(t.state))) commands.looper!({ op: 'stopAll' });
        else commands.looper!({ op: 'playAll' });
        break;
      default:
        return { ok: false, error: 'Unknown looper command' };
    }
    return { ok: true };
  };
  commands.setLooper = (a) => {
    if (Array.isArray(a.volume)) a.volume.forEach((v, i) => i < 2 && (looper.tracks[i]!.volume = Number(v)));
    if (Array.isArray(a.modes)) a.modes.forEach((m, i) => i < 2 && (looper.tracks[i]!.mode = m === 'recPlayOd' ? 'recPlayOd' : 'recOdPlay'));
    for (const key of ['master', 'metronomeVolume', 'countInBars', 'beatsPerBar', 'maxSeconds'] as const)
      if (typeof a[key] === 'number') looper[key] = a[key] as number;
    for (const key of ['metronome', 'metronomeMute'] as const) if (typeof a[key] === 'boolean') looper[key] = a[key] as boolean;
    if (a.stopMode === 'sudden' || a.stopMode === 'atEnd') looper.stopMode = a.stopMode;
    const all = JSON.parse(localStorage.getItem('openrig.settings') ?? '{}');
    all.looper = { ...(all.looper ?? {}), ...a };
    localStorage.setItem('openrig.settings', JSON.stringify(all));
    return { ok: true, looper: structuredClone(looper) };
  };
  commands.exportLoop = () => ({ ok: false, error: 'Exporting needs the app (the browser preview makes no sound)' });
  // The recorder (F22): a simulation with a demo song, to design with.
  const recSr = 48000;
  let recOn = false;
  const recTrackNames = ['Rhythm L', 'Rhythm R', 'Lead', 'Bass', 'Track 5', 'Track 6', 'Track 7', 'Backing'];
  const recProject: RecProject = {
    name: 'Demo Song',
    modified: false,
    saved: false,
    folder: '',
    sampleRate: recSr,
    rateOk: true,
    deviceRate: recSr,
    tempo: 120,
    beatsPerBar: 4,
    selected: 0,
    loop: { start: 0, end: 0, on: false },
    punch: { start: 0, end: 0, on: false },
    settings: { metronome: false, metronomeVolume: 0.5, countInBars: 0, speed: 1, pitch: 0, masterDb: 0, returnToStart: false, snap: true },
    tracks: recTrackNames.map((name, k) => ({
      name,
      volumeDb: 0,
      pan: 0,
      mute: false,
      solo: false,
      arm: false,
      input: 'left',
      eq: [0, 0, 0],
      rigBypass: k === 7,
      rigName: 'Default Rig',
      clips: [],
    })),
    sources: {},
    length: 0,
    canUndo: false,
    canRedo: false,
    undoLabel: '',
    redoLabel: '',
    hasClipboard: false,
  };
  const recSources = new Map<string, { name: string; length: number; channels: number; peaks: Uint8Array }>();
  let recNextClip = 1;
  let recNextSource = 1;
  let recUndo: { clips: RecClip[][]; label: string }[] = [];
  let recRedo: { clips: RecClip[][]; label: string }[] = [];
  let recClipboard: (RecClip & { rel: number })[] = [];
  const recStatus: RecorderStatus = {
    transport: 'stopped',
    recording: false,
    practice: false,
    position: 0,
    countIn: 0,
    beat: -1,
    beatCount: 0,
    peaks: Array(8).fill(0),
    frozen: Array(8).fill(1),
  };
  let recTake: { start: number; tracks: number[] } | null = null;
  let recPlayStart = 0;
  let recCountLeft = 0;
  const recSource = (name: string, length: number, channels: number, shape: (t: number) => number) => {
    const id = `s${recNextSource++}`;
    const peaks = new Uint8Array(Math.ceil(length / 256));
    for (let i = 0; i < peaks.length; ++i) peaks[i] = Math.max(0, Math.min(255, Math.round(255 * shape((i * 256) / recSr) * (0.75 + 0.25 * Math.random()))));
    recSources.set(id, { name, length, channels, peaks });
    return id;
  };
  const recCarve = (k: number, from: number, to: number) => {
    const out: RecClip[] = [];
    for (const c of recProject.tracks[k]!.clips) {
      const end = c.start + c.length;
      if (end <= from || c.start >= to) {
        out.push(c);
        continue;
      }
      if (c.start < from) out.push({ ...c, length: from - c.start, fadeOut: Math.min(c.fadeOut, from - c.start) });
      if (end > to) {
        const cut = to - c.start;
        out.push({ ...c, id: c.start < from ? recNextClip++ : c.id, start: to, offset: c.offset + cut, length: c.length - cut, fadeIn: 0 });
      }
    }
    recProject.tracks[k]!.clips = out.sort((a, b) => a.start - b.start);
  };
  const recPlace = (k: number, c: Omit<RecClip, 'id'> & { id?: number }) => {
    const clip = { ...c, id: c.id || recNextClip++, start: Math.max(0, c.start) } as RecClip;
    recCarve(k, clip.start, clip.start + clip.length);
    recProject.tracks[k]!.clips.push(clip);
    recProject.tracks[k]!.clips.sort((a, b) => a.start - b.start);
    return clip.id;
  };
  const recFind = (id: number) => {
    for (let k = 0; k < 8; ++k) {
      const c = recProject.tracks[k]!.clips.find((x) => x.id === id);
      if (c) return { k, c };
    }
    return null;
  };
  const recRemove = (id: number) => {
    for (const t of recProject.tracks) t.clips = t.clips.filter((c) => c.id !== id);
  };
  const recSnapshot = () => recProject.tracks.map((t) => t.clips.map((c) => ({ ...c })));
  const recCheckpoint = (label: string) => {
    recUndo = [...recUndo, { clips: recSnapshot(), label }].slice(-100);
    recRedo = [];
  };
  const recChanged = (edit = true) => {
    if (edit) recProject.modified = true;
    recProject.sources = Object.fromEntries([...recSources].map(([id, s]) => [id, { name: s.name, length: s.length, channels: s.channels }]));
    recProject.length = Math.max(0, ...recProject.tracks.flatMap((t) => t.clips.map((c) => c.start + c.length)));
    recProject.canUndo = recUndo.length > 0;
    recProject.canRedo = recRedo.length > 0;
    recProject.undoLabel = recUndo.at(-1)?.label ?? '';
    recProject.redoLabel = recRedo.at(-1)?.label ?? '';
    recProject.hasClipboard = recClipboard.length > 0;
    emit('recorder', structuredClone(recProject));
  };
  const recDemo = () => {
    const beat = recSr / 2;
    const backing = recSource('Backing Track', 64 * beat, 2, (t) => 0.55 + 0.25 * Math.abs(Math.sin(t * Math.PI * 2)) * (t % 2 < 0.1 ? 1.4 : 1));
    recPlace(7, { source: backing, start: 0, offset: 0, length: 64 * beat, gainDb: -3, fadeIn: 0, fadeOut: beat * 2, curve: 'smooth' });
    const riff = recSource('Take 1', 32 * beat, 1, (t) => (t % 0.5 < 0.06 ? 0.9 : 0.45 * Math.exp(-(t % 0.5) * 3)));
    recPlace(0, { source: riff, start: 8 * beat, offset: 0, length: 32 * beat, gainDb: 0, fadeIn: 0, fadeOut: 0, curve: 'smooth' });
    const riff2 = recSource('Take 2', 32 * beat, 1, (t) => (t % 0.5 < 0.05 ? 0.85 : 0.4 * Math.exp(-(t % 0.5) * 2.5)));
    recPlace(1, { source: riff2, start: 8 * beat, offset: 0, length: 32 * beat, gainDb: 0, fadeIn: 0, fadeOut: 0, curve: 'smooth' });
    recProject.tracks[0]!.pan = -0.8;
    recProject.tracks[1]!.pan = 0.8;
    const lead = recSource('Take 3', 16 * beat, 1, (t) => 0.5 + 0.35 * Math.sin(t * 3) ** 2);
    recPlace(2, { source: lead, start: 24 * beat, offset: 0, length: 16 * beat, gainDb: 2, fadeIn: beat / 2, fadeOut: beat, curve: 'smooth' });
    recProject.loop = { start: 24 * beat, end: 40 * beat, on: false };
  };
  const recTick = (dt: number) => {
    const s = recStatus;
    const beatLen = (60 / recProject.tempo) * recSr;
    if (s.transport === 'countIn') {
      recCountLeft -= dt * recSr;
      s.countIn = Math.max(0, Math.ceil(recCountLeft / beatLen));
      const b = Math.floor((recProject.settings.countInBars * recProject.beatsPerBar * beatLen - recCountLeft) / beatLen);
      if (b !== s.beatCount) {
        s.beatCount = b;
        s.beat = b % recProject.beatsPerBar;
      }
      if (recCountLeft <= 0) {
        s.transport = 'playing';
        recStartTake();
      }
    } else if (s.transport === 'playing') {
      const before = s.position;
      s.position += dt * recSr * recProject.settings.speed;
      const { loop } = recProject;
      if (loop.on && loop.end > loop.start && before < loop.end && s.position >= loop.end) s.position = loop.start + (s.position - loop.end);
      const b = Math.floor(s.position / beatLen);
      if (b !== Math.floor(before / beatLen)) {
        s.beatCount++;
        s.beat = b % recProject.beatsPerBar;
      }
    }
    s.practice = recProject.settings.speed !== 1 || recProject.settings.pitch !== 0;
    const solo = recProject.tracks.some((t) => t.solo);
    s.peaks = recProject.tracks.map((t, k) => {
      if (s.transport !== 'playing') return 0;
      if (s.recording && t.arm) return 0.25 + Math.random() * 0.4;
      const c = t.clips.find((x) => s.position >= x.start && s.position < x.start + x.length);
      if (!c || t.mute || (solo && !t.solo)) return 0;
      const src = recSources.get(c.source);
      const v = (src?.peaks[Math.floor((c.offset + s.position - c.start) / 256)] ?? 0) / 255;
      return v * v * 10 ** ((t.volumeDb + c.gainDb) / 20) * (k === 7 ? 0.8 : 1);
    });
  };
  const recStartTake = () => {
    const tracks = recProject.tracks.flatMap((t, k) => (t.arm ? [k] : []));
    if (!tracks.length) return;
    recStatus.recording = true;
    recTake = { start: recStatus.position, tracks };
  };
  const recEndTake = () => {
    if (!recTake) return;
    const { punch } = recProject;
    let from = recTake.start;
    let to = recStatus.position;
    if (punch.on) {
      from = Math.max(from, punch.start);
      to = Math.min(to, punch.end);
    }
    recStatus.recording = false;
    const take = recTake;
    recTake = null;
    if (to - from < 64) return;
    recCheckpoint('Record');
    for (const k of take.tracks) {
      const id = recSource(`Take ${recNextSource}`, to - from, recProject.tracks[k]!.input === 'stereo' ? 2 : 1, (t) => 0.4 + 0.4 * Math.abs(Math.sin(t * 5)));
      recPlace(k, { source: id, start: from, offset: 0, length: to - from, gainDb: 0, fadeIn: 0, fadeOut: 0, curve: 'smooth' });
    }
    recChanged();
  };
  commands.recorderEnable = () => {
    if (!recOn) {
      recOn = true;
      recDemo();
      recChanged(false);
    }
    return { ok: true, project: structuredClone(recProject) };
  };
  commands.recorderView = () => ({ ok: true });
  commands.recorder = (a) => {
    const s = recStatus;
    switch (a.op) {
      case 'play':
        if (s.transport === 'stopped') {
          s.transport = 'playing';
          recPlayStart = s.position;
        }
        break;
      case 'stop':
        if (s.transport === 'stopped') s.position = 0;
        else {
          recEndTake();
          s.transport = 'stopped';
          if (recProject.settings.returnToStart) s.position = recPlayStart;
        }
        break;
      case 'playStop':
        return commands.recorder!({ op: s.transport === 'stopped' ? 'play' : 'stop' });
      case 'record':
        if (s.practice) return { ok: false, error: 'Recording is off while the speed or pitch is changed' };
        if (s.transport === 'stopped') {
          recPlayStart = s.position;
          if (recProject.settings.countInBars > 0) {
            s.transport = 'countIn';
            recCountLeft = recProject.settings.countInBars * recProject.beatsPerBar * (60 / recProject.tempo) * recSr;
          } else {
            s.transport = 'playing';
            recStartTake();
          }
        } else if (s.transport === 'countIn') s.transport = 'stopped';
        else if (s.recording) recEndTake();
        else recStartTake();
        break;
      case 'rewind':
        s.position = recProject.loop.on && s.position !== recProject.loop.start ? recProject.loop.start : 0;
        break;
      case 'locate':
        s.position = Math.max(0, Number(a.position) || 0);
        break;
      default:
        return { ok: false, error: 'Unknown transport command' };
    }
    return { ok: true };
  };
  commands.recorderSet = (a) => {
    for (const key of ['loop', 'punch'] as const)
      if (a[key]) {
        const r = { ...recProject[key], ...(a[key] as object) };
        recProject[key] = { ...r, on: !!r.on && r.end > r.start };
      }
    const st = recProject.settings as unknown as Record<string, unknown>;
    for (const key of Object.keys(recProject.settings)) if (key in a) st[key] = a[key];
    recProject.settings.speed = Math.min(2, Math.max(0.5, recProject.settings.speed));
    if (typeof a.beatsPerBar === 'number') recProject.beatsPerBar = a.beatsPerBar;
    recChanged();
    return { ok: true };
  };
  commands.recorderTrack = (a) => {
    const t = recProject.tracks[Number(a.track ?? recProject.selected)];
    if (!t) return { ok: false, error: 'No such track' };
    for (const key of ['name', 'volumeDb', 'pan', 'mute', 'solo', 'arm', 'input', 'eq', 'rigBypass'] as const)
      if (key in a) (t as unknown as Record<string, unknown>)[key] = a[key];
    recChanged();
    return { ok: true };
  };
  commands.recorderSelect = (a) => {
    recProject.selected = Math.min(7, Math.max(0, Number(a.track) || 0));
    recChanged(false);
    return { ok: true };
  };
  commands.recorderUndo = () => {
    const step = recUndo.at(-1);
    if (!step) return { ok: false, error: 'Nothing to undo' };
    recRedo = [...recRedo, { clips: recSnapshot(), label: step.label }];
    recUndo = recUndo.slice(0, -1);
    recProject.tracks.forEach((t, k) => (t.clips = step.clips[k]!));
    recChanged();
    return { ok: true };
  };
  commands.recorderRedo = () => {
    const step = recRedo.at(-1);
    if (!step) return { ok: false, error: 'Nothing to redo' };
    recUndo = [...recUndo, { clips: recSnapshot(), label: step.label }];
    recRedo = recRedo.slice(0, -1);
    recProject.tracks.forEach((t, k) => (t.clips = step.clips[k]!));
    recChanged();
    return { ok: true };
  };
  commands.recorderEdit = (a) => {
    const ids = (Array.isArray(a.clips) ? a.clips : []).map(Number);
    const found = recFind(Number(a.clip));
    if (a.op === 'copy') {
      const picked = ids.map(recFind).filter((x): x is { k: number; c: RecClip } => !!x);
      if (!picked.length) return { ok: false, error: 'Nothing selected to copy' };
      const first = Math.min(...picked.map((p) => p.c.start));
      const top = Math.min(...picked.map((p) => p.k));
      recClipboard = picked.map((p) => ({ ...p.c, start: p.c.start - first, rel: p.k - top }));
      recChanged(false);
      return { ok: true };
    }
    const before = recSnapshot();
    let ok = true;
    let label = 'Edit';
    switch (a.op) {
      case 'move':
        label = 'Move Clip';
        if (!found) ok = false;
        else {
          recRemove(found.c.id);
          recPlace(Number(a.track), { ...found.c, start: Number(a.start) });
        }
        break;
      case 'trim': {
        label = 'Trim Clip';
        if (!found) {
          ok = false;
          break;
        }
        const c = { ...found.c };
        const srcLen = recSources.get(c.source)?.length ?? c.offset + c.length;
        if (typeof a.start === 'number') {
          const s = Math.min(Math.max(a.start, c.start - c.offset), c.start + c.length - 64);
          c.offset += s - c.start;
          c.length -= s - c.start;
          c.start = s;
        }
        if (typeof a.end === 'number') c.length = Math.min(Math.max(a.end, c.start + 64), c.start + srcLen - c.offset) - c.start;
        recRemove(c.id);
        recPlace(found.k, c);
        break;
      }
      case 'split': {
        label = 'Split Clip';
        const at = Number(a.at);
        if (!found || at <= found.c.start || at >= found.c.start + found.c.length) ok = false;
        else {
          const left = { ...found.c, length: at - found.c.start, fadeOut: 0 };
          const right = { ...found.c, id: recNextClip++, start: at, offset: found.c.offset + left.length, length: found.c.length - left.length, fadeIn: 0 };
          recRemove(found.c.id);
          recProject.tracks[found.k]!.clips.push(left, right);
          recProject.tracks[found.k]!.clips.sort((x, y) => x.start - y.start);
        }
        break;
      }
      case 'delete':
      case 'cut':
        label = a.op === 'cut' ? 'Cut' : 'Delete';
        if (a.op === 'cut') commands.recorderEdit!({ op: 'copy', clips: ids });
        ok = ids.some((id: number) => recFind(id));
        ids.forEach(recRemove);
        break;
      case 'gain':
        label = 'Clip Gain';
        if (!found) ok = false;
        else found.c.gainDb = Math.min(12, Math.max(-60, Number(a.db) || 0));
        break;
      case 'fades':
        label = 'Fades';
        if (!found) ok = false;
        else {
          if (typeof a.fadeIn === 'number') found.c.fadeIn = Math.max(0, Math.min(a.fadeIn, found.c.length - found.c.fadeOut));
          if (typeof a.fadeOut === 'number') found.c.fadeOut = Math.max(0, Math.min(a.fadeOut, found.c.length - found.c.fadeIn));
          if (typeof a.curve === 'string') found.c.curve = a.curve as RecClip['curve'];
        }
        break;
      case 'duplicate':
        label = 'Duplicate';
        if (!found) ok = false;
        else recPlace(found.k, { ...found.c, id: 0, start: found.c.start + found.c.length });
        break;
      case 'paste':
        label = 'Paste';
        ok = recClipboard.length > 0;
        for (const c of recClipboard) recPlace(Math.min(7, Number(a.track) + c.rel), { ...c, id: 0, start: c.start + Number(a.at) });
        break;
      default:
        return { ok: false, error: 'Unknown edit' };
    }
    if (!ok) return { ok: false, error: 'That edit can’t be made here' };
    recUndo = [...recUndo, { clips: before, label }].slice(-100);
    recRedo = [];
    recChanged();
    return { ok: true };
  };
  commands.recorderPeaks = (a) => {
    const s = recSources.get(String(a.source));
    if (!s) return { ok: false, error: 'No such audio' };
    let binary = '';
    for (let i = 0; i < s.peaks.length; i += 0x8000) binary += String.fromCharCode(...s.peaks.subarray(i, i + 0x8000));
    return { ok: true, step: 256, peaks: btoa(binary) };
  };
  commands.recorderNew = () => {
    recProject.tracks.forEach((t, k) => Object.assign(t, { clips: [], name: `Track ${k + 1}`, arm: false, mute: false, solo: false, rigBypass: false }));
    Object.assign(recProject, {
      name: 'Untitled',
      modified: false,
      saved: false,
      loop: { start: 0, end: 0, on: false },
      punch: { start: 0, end: 0, on: false },
    });
    recUndo = [];
    recRedo = [];
    recStatus.position = 0;
    recChanged(false);
    return { ok: true };
  };
  for (const name of ['recorderOpen', 'recorderSave', 'recorderImport', 'recorderBounce', 'recorderUploadBegin'])
    commands[name] = () => ({ ok: false, error: 'Files need the app (the browser preview has no disk access)' });
  commands.recorderCheckpoint = () => {
    recCheckpoint('Edit');
    return { ok: true };
  };

  commands.getTunerSettings = () => ({ ok: true, settings: tunerSettings });
  commands.setTunerSettings = (a) => {
    const n = (k: keyof TunerSettings, lo: number, hi: number) => Math.min(hi, Math.max(lo, Number(a[k] ?? tunerSettings[k])));
    tunerSettings = {
      reference: n('reference', 415, 466),
      transpose: Math.round(n('transpose', -12, 12)),
      temperament: Math.round(n('temperament', 0, 7)),
      root: Math.round(n('root', 0, 11)),
    };
    return { ok: true, settings: tunerSettings };
  };
  const midiJson = () => JSON.parse(JSON.stringify(midiState)) as MidiState;
  // Live Mode (F23): the screen side of it; the footswitches are C++.
  let liveOn = false;
  let liveMode: LiveModeName = 'preset';
  let liveBase: LiveModeName = 'preset';
  let liveBank = 0;
  let liveLearning = -1;
  let liveCalibrating = false;
  let liveSent = '';
  const liveSetList = () =>
    Object.keys(midiState.programs)
      .map(Number)
      .filter((n) => midiState.programs[String(n)])
      .sort((a, b) => a - b);
  const liveBanks = () => {
    const list = liveSetList();
    return list.length ? Math.floor(list[list.length - 1]! / 4) + 1 : 1;
  };
  const liveStompNodes = () =>
    zoneSpecs
      .filter((z) => z.role === 'stomps')
      .flatMap((z) => zones.get(z.id) ?? [])
      .slice(0, 4)
      .map((id) => nodes.get(id)!)
      .filter(Boolean);
  const liveJson = (): LiveState => {
    const names = Object.fromEntries(summaries().map((p) => [p.id, p.name]));
    const allIds = zoneSpecs.flatMap((z) => zones.get(z.id) ?? []);
    const pedal = allIds.map((id) => nodes.get(id)!).find((n) => n && (n.type === 'wah' || n.type === 'volume'));
    const pedalParam = pedal?.params.find((p) => p.id === (pedal.type === 'wah' ? 'pedal' : 'position'));
    return {
      mode: liveMode,
      baseMode: liveBase,
      gestures: midiState.live!.momentary && midiState.live!.holds,
      bank: liveBank,
      banks: liveBanks(),
      setList: liveSetList().length,
      slots: [0, 1, 2, 3].map((i) => {
        const program = liveBank * 4 + i;
        const id = midiState.programs[String(program)] ?? '';
        return { program, id, name: id ? (names[id] ?? '(missing preset)') : '', missing: !!id && !(id in names), current: !!id && id === preset.id };
      }),
      stomps: liveStompNodes().map((n) => ({ node: n.id, name: n.name, type: n.type, on: !n.bypass })),
      chain: allIds
        .map((id) => nodes.get(id)!)
        .filter(Boolean)
        .map((n) => ({ node: n.id, name: n.name, category: n.category, on: !n.bypass })),
      expression:
        pedal && pedalParam ? { node: pedal.id, name: pedal.name, value: (pedalParam.value - pedalParam.min) / (pedalParam.max - pedalParam.min) } : null,
      presetName: preset.info.name,
      modified: preset.modified,
      learning: liveLearning,
      calibrating: liveCalibrating,
      tempo,
    };
  };
  const liveSync = () => {
    const now = liveJson();
    const text = JSON.stringify(now);
    if (text !== liveSent) {
      liveSent = text;
      emit('live', now);
    }
  };
  const liveSetMode = (m: LiveModeName) => {
    if (m === liveMode) return;
    if (liveMode === 'preset' || liveMode === 'stomp') liveBase = liveMode;
    if (m === 'preset' || m === 'stomp') liveBase = m;
    const tuner = globals.find((g) => g.id === 'global.tuner');
    if (tuner) tuner.value = m === 'tuner' ? 1 : 0;
    emit('values', { globals: { 'global.tuner': m === 'tuner' ? 1 : 0 } });
    liveMode = m;
  };
  commands.liveView = (a) => {
    liveOn = Boolean(a.open);
    liveSent = '';
    if (!liveOn && liveMode === 'tuner') liveSetMode(liveBase);
    return { ok: true, live: liveOn ? liveJson() : null };
  };
  commands.setFullScreen = () => ({ ok: false, error: 'Full screen needs the app' });
  commands.live = (a) => {
    if (!liveOn) return { ok: false, error: "Live Mode isn't open" };
    const loadProgram = (program: number) => {
      const id = midiState.programs[String(program)];
      if (id && id !== preset.id) commands.loadPreset!({ id });
    };
    switch (a.op) {
      case 'slot':
        loadProgram(liveBank * 4 + Number(a.slot));
        break;
      case 'stomp': {
        const n = liveStompNodes()[Number(a.stomp)];
        if (n) commands.setBypass!({ node: n.id, bypass: !n.bypass });
        break;
      }
      case 'bank':
        liveBank = (liveBank + (Number(a.step) < 0 ? -1 : 1) + liveBanks()) % liveBanks();
        break;
      case 'preset': {
        const list = liveSetList();
        if (!list.length) break;
        const at = list.findIndex((p) => midiState.programs[String(p)] === preset.id);
        const next = at < 0 ? 0 : (at + (Number(a.step) < 0 ? -1 : 1) + list.length) % list.length;
        loadProgram(list[next]!);
        break;
      }
      case 'mode':
        if (!['preset', 'stomp', 'tuner', 'tap', 'looper'].includes(String(a.mode))) return { ok: false, error: 'Unknown mode' };
        liveSetMode(a.mode as LiveModeName);
        break;
      case 'tap':
        commands.tapTempo!({});
        break;
      case 'looper':
        if (a.what === 'track') commands.looper!({ op: 'press', track: a.track });
        else if (a.what === 'undo') commands.looper!({ op: 'undo', track: a.track });
        else commands.looper!({ op: 'playStop' });
        break;
      case 'assign': {
        const id = a.preset === 'current' ? preset.id : String(a.preset ?? '');
        if (a.preset === 'current' && !id) return { ok: false, error: 'Save the preset first: only saved presets can go in the set list' };
        if (id) midiState.programs[String(a.program)] = id;
        else delete midiState.programs[String(a.program)];
        emit('midi', midiJson());
        break;
      }
      case 'fill':
        midiState.programs = Object.fromEntries(
          summaries()
            .slice(0, 128)
            .map((p, i) => [String(i), p.id]),
        );
        emit('midi', midiJson());
        break;
      case 'learn':
        liveLearning = Number(a.what);
        if (liveLearning >= 0)
          window.setTimeout(() => {
            if (liveLearning < 0) return;
            if (liveLearning === 4) midiState.live!.expressionCc = 11;
            else midiState.live!.switches[liveLearning] = { kind: 'cc', number: 20 + liveLearning };
            liveLearning = -1;
            emit('midi', midiJson());
          }, 1200);
        break;
      case 'calibrate':
        if (a.on) liveCalibrating = true;
        else {
          if (a.keep !== false) Object.assign(midiState.live!, { expressionMin: 6, expressionMax: 121 });
          liveCalibrating = false;
          emit('midi', midiJson());
        }
        break;
      default:
        return { ok: false, error: 'Unknown Live command' };
    }
    if (preset.id) {
      const at = liveSetList().find((p) => midiState.programs[String(p)] === preset.id);
      if (at !== undefined && a.op !== 'bank') liveBank = Math.floor(at / 4);
    }
    liveSync();
    return { ok: true };
  };

  // One model's settings: copy/paste and presets (kept in memory here).
  let nodeClip: { type: string; params: Record<string, number> } | null = null;
  const modelPresets = new Map<string, Map<string, Record<string, number>>>();
  const paramsOf = (n: NodeInfo) => Object.fromEntries(n.params.map((p) => [p.id, p.value]));
  const applyParams = (n: NodeInfo, values: Record<string, number>) => {
    for (const p of n.params) if (p.id in values) p.value = values[p.id]!;
    emit('values', { nodes: { [String(n.id)]: { params: paramsOf(n) } } });
  };
  const presetNames = (type: string) => [...(modelPresets.get(type)?.keys() ?? [])].sort();
  commands.copyNode = (a) => {
    const n = nodes.get(Number(a.node));
    if (!n) return { ok: false, error: 'No such block' };
    nodeClip = { type: n.type, params: paramsOf(n) };
    return { ok: true, type: n.type };
  };
  commands.pasteNode = (a) => {
    const n = nodes.get(Number(a.node));
    if (!n || !nodeClip || nodeClip.type !== n.type) return { ok: false, error: 'Settings can only be pasted onto the same model' };
    applyParams(n, nodeClip.params);
    return { ok: true };
  };
  commands.modelPresets = (a) => ({ ok: true, presets: presetNames(String(a.type)) });
  commands.modelPresetSave = (a) => {
    const n = nodes.get(Number(a.node));
    const name = String(a.name ?? '').trim();
    if (!n) return { ok: false, error: 'No such block' };
    if (!name) return { ok: false, error: 'Give the preset a name' };
    if (!modelPresets.has(n.type)) modelPresets.set(n.type, new Map());
    modelPresets.get(n.type)!.set(name, paramsOf(n));
    return { ok: true, presets: presetNames(n.type) };
  };
  commands.modelPresetLoad = (a) => {
    const n = nodes.get(Number(a.node));
    const values = n && modelPresets.get(n.type)?.get(String(a.name));
    if (!n || !values) return { ok: false, error: "That preset can't be read" };
    applyParams(n, values);
    return { ok: true };
  };
  commands.modelPresetDelete = (a) => {
    modelPresets.get(String(a.type))?.delete(String(a.name));
    return { ok: true, presets: presetNames(String(a.type)) };
  };

  commands.diAutoAlign = () => {
    const p = mixer.params.find((x) => x.id === 'di.delay');
    if (!p) return { ok: false, error: 'No DI' };
    p.value = 1.3;
    emit('values', { nodes: { [String(mixer.id)]: { params: { 'di.delay': p.value } } } });
    return { ok: true, delay: p.value };
  };

  commands.getMidi = () => ({ ok: true, midi: midiJson() });
  commands.setMidi = (a) => {
    if (Array.isArray(a.global)) midiState.global = a.global as MidiBinding[];
    if (Array.isArray(a.preset)) midiState.preset = a.preset as MidiBinding[];
    if (Array.isArray(a.automation)) midiState.automation = a.automation as MidiState['automation'];
    if (a.programs && typeof a.programs === 'object') midiState.programs = a.programs as Record<string, string>;
    if (typeof a.programChannel === 'number') midiState.programChannel = a.programChannel;
    if (a.live && typeof a.live === 'object') midiState.live = { ...midiState.live!, ...(a.live as object) };
    emit('midi', midiJson());
    return { ok: true, midi: midiJson() };
  };
  // Learn: the pretend controller answers with a CC after a moment.
  commands.midiLearn = (a) => {
    const scope = a.scope === 'global' ? 'global' : 'preset';
    const binding = a.binding as MidiBinding;
    if (!binding || !['param', 'bypass', 'global', 'command', 'slot', 'pedal'].includes(binding.target)) return { ok: false, error: 'Unknown MIDI target' };
    window.clearTimeout(learnTimer);
    midiState.learning = true;
    emit('midi', midiJson());
    learnTimer = window.setTimeout(() => {
      midiCount += 1;
      const same = (b: MidiBinding) =>
        b.target === binding.target && (b.node ?? 0) === (binding.node ?? 0) && (b.id ?? '') === (binding.id ?? '') && (b.slot ?? 0) === (binding.slot ?? 0);
      const latch = binding.target === 'bypass' || binding.target === 'slot';
      const learned: MidiBinding = { ...binding, latch, cc: 20 + ((midiCount * 7) % 30) };
      midiState[scope] = [...midiState[scope].filter((b) => !same(b)), learned];
      midiState.learning = false;
      if (scope === 'preset') preset.modified = true;
      emit('midi', midiJson());
      pushSession();
    }, 1600);
    return { ok: true };
  };
  commands.cancelMidiLearn = () => {
    window.clearTimeout(learnTimer);
    midiState.learning = false;
    emit('midi', midiJson());
    return { ok: true };
  };
  commands.selectAb = (a) => {
    const slot = (Number(a.slot) === 1 ? 1 : 0) as 0 | 1;
    if (slot === abActive) return { ok: true };
    const current = rigDoc();
    record(capture(), '', slot === 0 ? 'Switch to A' : 'Switch to B');
    const target = abSlots[slot];
    if (target) restore(target);
    abSlots[abActive] = current;
    abSlots[slot] = null;
    abActive = slot;
    pushSession();
    return { ok: true };
  };
  commands.copyAb = () => {
    abSlots[abActive === 0 ? 1 : 0] = rigDoc();
    return { ok: true };
  };

  // Settings persist in the browser's storage while developing.
  // A pretend interface, so the Audio & MIDI page can be tried in a browser.
  const audio = {
    types: ['CoreAudio'],
    type: 'CoreAudio',
    inputs: ['USB Interface', 'Built-in Microphone'],
    outputs: ['USB Interface', 'Built-in Speakers'],
    input: 'USB Interface',
    output: 'USB Interface',
    running: true,
    sampleRates: [44100, 48000, 88200, 96000],
    bufferSizes: [32, 64, 128, 256, 512, 1024],
    sampleRate: 48000,
    bufferSize: 128,
    inputChannels: ['Input 1', 'Input 2'],
    outputChannels: ['Main L', 'Main R', 'Line 3', 'Line 4'],
    inputActive: [0],
    outputActive: [0, 1],
    inputLatency: 38,
    outputLatency: 52,
    bitDepth: 24,
    xruns: 0,
    cpu: 0.08,
    hasControlPanel: false,
    rigLatency: 3,
    muteInput: false,
    error: '',
    midiInputs: [
      { id: 'fc', name: 'Foot Controller', on: true },
      { id: 'kb', name: 'USB Keyboard', on: false },
    ],
  };
  commands.getAudio = () => ({ ok: true, audio: { ...audio } });
  commands.setAudio = (a) => {
    const midi = a.midiInput as { id: string; on: boolean } | undefined;
    if (midi) audio.midiInputs = audio.midiInputs.map((m) => (m.id === midi.id ? { ...m, on: midi.on } : m));
    for (const k of ['input', 'output', 'sampleRate', 'bufferSize', 'muteInput', 'type'] as const) if (k in a) (audio as Record<string, unknown>)[k] = a[k];
    if (Array.isArray(a.inputChannels)) audio.inputActive = a.inputChannels as number[];
    if (Array.isArray(a.outputChannels)) audio.outputActive = a.outputChannels as number[];
    return { ok: true, audio: { ...audio } };
  };
  commands.getSettings = () => ({ ok: true, settings: JSON.parse(localStorage.getItem('openrig.settings') ?? '{}') });
  commands.setSetting = (args) => {
    const all = JSON.parse(localStorage.getItem('openrig.settings') ?? '{}');
    all[String(args.key)] = args.value;
    localStorage.setItem('openrig.settings', JSON.stringify(all));
    return { ok: true };
  };

  return {
    isNative: false,
    async invoke(command, args = {}) {
      const fn = commands[command];
      return fn ? fn(args) : { ok: false, error: `Unknown command: ${command}` };
    },
    on(event, fn) {
      if (!listeners.has(event)) listeners.set(event, new Set());
      listeners.get(event)!.add(fn);
      return () => listeners.get(event)?.delete(fn);
    },
  };
}

const sampleImportReport: Session['imported'] = {
  name: 'My Old Rack',
  lines: [
    {
      kind: 'substituted',
      source: 'Skreamer',
      text: "became OpenRig's Overdrive; carried over: Drive, Tone, Level",
      target: 'Overdrive',
      carried: ['Drive', 'Tone', 'Level'],
    },
    {
      kind: 'substituted',
      source: 'Noise Gate',
      text: "became OpenRig's Noise Gate; carried over: Threshold -33.0 dB; not carried: its release of 15924 ms (longer than this one goes)",
      target: 'Noise Gate',
      carried: ['Threshold -33.0 dB'],
      missed: ['its release of 15924 ms (longer than this one goes)'],
    },
    {
      kind: 'substituted',
      source: 'Ultrasonic',
      text: "Path A: became OpenRig's Ironclad, its nearest kind of amp; carried over: Gain, Bass, Middle, Treble, Presence, Master",
      target: 'Ironclad',
      where: 'Path A',
      detail: 'the nearest kind of amp',
      carried: ['Gain', 'Bass', 'Middle', 'Treble', 'Presence', 'Master'],
    },
    {
      kind: 'carried',
      source: 'Reflektor',
      text: 'Path A: its own impulse response is loaded in the IR Loader, saved as Studio 412.wav',
      target: 'IR Loader',
      where: 'Path A',
      detail: 'its own impulse response, saved as Studio 412.wav',
    },
    {
      kind: 'substituted',
      source: 'EQ Graphic',
      text: "Path B: became OpenRig's Graphic EQ 10, at OpenRig's default settings (off, as in the file)",
      target: 'Graphic EQ 10',
      where: 'Path B',
      off: true,
    },
    {
      kind: 'substituted',
      source: 'PsycheDelay',
      text: "Path B: became OpenRig's Stereo Delay; carried over: Feedback, Cross, Mix",
      target: 'Stereo Delay',
      where: 'Path B',
      carried: ['Feedback', 'Cross', 'Mix'],
    },
    { kind: 'skipped', source: 'Grain Delay', text: "OpenRig doesn't know this component yet", detail: "OpenRig doesn't know this component yet" },
    { kind: 'carried', source: 'Tempo', text: '110.00 BPM, as in the file', target: 'Tempo', detail: '110.00 BPM' },
    {
      kind: 'note',
      source: '',
      text: "Knobs are carried over by position. Most times, frequencies and thresholds are left at OpenRig's defaults: the file doesn't say what they are.",
    },
    {
      kind: 'note',
      source: '',
      text: "This is the same kind of rig in the same order, built from OpenRig's own gear. It won't sound the same as the original: adjust it by ear.",
    },
  ],
};
