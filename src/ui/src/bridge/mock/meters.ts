// Meters and the tuner, moving as if someone were playing.
import { branchesOf } from '../routing';
import type { TunerSettings } from '../types';
import { scopeReading } from './scope';
import { commands, emit } from './host';
import { liveCalibrating, liveOn, liveSync } from './live';
import { looper, looperOn, tickLooper } from './looper';
import { midiActivity, midiCount } from './midi';
import { recOn, recTick } from './recorder';
import { recStatus } from './recorderProject';
import { chainType, globals, mixer, nodes, zoneSpecs } from './rig';

// Fake meters so the UI looks alive, and a guitarist tuning up: each
// string starts out flat or sharp and is brought into tune.
const strings: [string, number, number][] = [
  ['E', 2, 82.41],
  ['A', 2, 110.0],
  ['D', 3, 146.83],
  ['G', 3, 196.0],
  ['B', 3, 246.94],
  ['E', 4, 329.63],
];
let tunerWatched = false;

let strobePhase = 0;
let tunerSettings: TunerSettings = { reference: 440, transpose: 0, temperament: 0, root: 0 };
export function startMeters() {
  let t = 0;
  setInterval(() => {
    t += 1;
    if (t % 47 === 0 || (t % 47 < 4 && t % 2 === 0)) midiActivity(); // a controller that's occasionally touched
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
    const scope = scopeReading(t, out);
    if (scope) payload.scope = scope;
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
}
// The strobe pattern: a guitar-ish wave that drifts by how far off it is.
function strobeFor(cents: number) {
  strobePhase = (strobePhase + cents * 0.0009 + 4) % 2;
  return Array.from({ length: 64 }, (_, i) => {
    const x = (i / 32 + strobePhase) * Math.PI * 2;
    return Math.round((0.72 * Math.sin(x) + 0.28 * Math.sin(2 * x + 0.6)) * 1000) / 1000;
  });
}

commands.setTunerView = (a) => {
  tunerWatched = Boolean(a.open);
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
