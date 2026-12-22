// Live Mode (F23): the screen side of it; the footswitches are C++.
import type { LiveModeName, LiveState } from '../types';
import { commands, emit } from './host';
import { midiJson, midiState } from './midi';
import { summaries } from './presets';
import { globals, nodes, tempo, zoneSpecs, zones } from './rig';
import { preset } from './session';

// Live Mode (F23): the screen side of it; the footswitches are C++.
export let liveOn = false;
let liveMode: LiveModeName = 'preset';
let liveBase: LiveModeName = 'preset';
let liveBank = 0;
let liveLearning = -1;
export let liveCalibrating = false;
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
export const liveSync = () => {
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
