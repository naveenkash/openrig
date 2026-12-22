// Presets, A/B, undo and redo.
import type { RigDoc } from '../routing';
import type { PresetInfo, PresetSummary } from '../types';
import { commands, emit } from './host';
import { sampleImportReport } from './importReport';
import { apply, capture, gear, restore, rigDoc } from './rig';
import { abActive, abSlots, endMerge, infoOf, openPreset, preset, pushSession, record, redoStack, setAb, undoStack } from './session';

// The preset file format (src/presets/Preset.h).
interface PresetDoc extends Partial<PresetInfo> {
  format?: string;
  schemaVersion?: number;
  rig: RigDoc;
}

// The same factory presets the plugin compiles in.
const factoryFiles = import.meta.glob<{ default: PresetDoc }>('../../../../../assets/presets/factory/*.json', { eager: true });
const factory: Record<string, PresetDoc> = Object.fromEntries(
  Object.entries(factoryFiles).map(([path, mod]) => [
    `factory/${path
      .split('/')
      .pop()!
      .replace(/\.json$/, '')}`,
    mod.default,
  ]),
);

const userPresets = (): Record<string, PresetDoc> => JSON.parse(localStorage.getItem('openrig.presets') ?? '{}');
const storeUserPresets = (all: Record<string, PresetDoc>) => localStorage.setItem('openrig.presets', JSON.stringify(all));
const readPreset = (id: string): PresetDoc | undefined => factory[id] ?? userPresets()[id];

// The preview has no translator for other programs' racks; "?importReport"
// in the address shows what the report looks like.
if (window.location.search.includes('importReport')) window.setTimeout(() => emit('values', { session: { imported: sampleImportReport } }), 300);

export const summaries = (): PresetSummary[] => {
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
  openPreset(id, infoOf(doc));
  setAb(0, [null, null]);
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
  openPreset(id, info);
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
  endMerge();
  preset.modified = true;
  pushSession();
  return { ok: true };
};
commands.redo = () => {
  const step = redoStack.pop();
  if (!step) return { ok: false, error: 'Nothing to redo' };
  undoStack.push({ ...capture(), label: step.label });
  apply(step);
  endMerge();
  preset.modified = true;
  pushSession();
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
  setAb(slot, abSlots);
  pushSession();
  return { ok: true };
};
commands.copyAb = () => {
  abSlots[abActive === 0 ? 1 : 0] = rigDoc();
  return { ok: true };
};
