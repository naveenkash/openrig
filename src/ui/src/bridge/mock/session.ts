// What is loaded and what can be undone: the preset, A/B and the undo steps.
import type { RigDoc } from '../routing';
import type { PresetInfo, Session } from '../types';
import { emit } from './host';

export const infoOf = (doc: Partial<PresetInfo>): PresetInfo => ({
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

export let preset = { id: '', info: infoOf({ name: 'Default Rig' }), modified: false };
export let abActive: 0 | 1 = 0;
export let abSlots: [RigDoc | null, RigDoc | null] = [null, null];
export interface Step {
  rig: RigDoc;
  ab: 0 | 1;
  slots: [RigDoc | null, RigDoc | null];
  label: string;
}
export const undoStack: Step[] = [];
export const redoStack: Step[] = [];
let lastKey = '';
let lastMs = -1e9;

export function openPreset(id: string, info: PresetInfo) {
  preset = { id, info, modified: false };
}
export function setAb(active: 0 | 1, slots: [RigDoc | null, RigDoc | null]) {
  abActive = active;
  abSlots = slots;
}
// The next edit is a new undo step, however soon it comes.
export function endMerge() {
  lastKey = '';
}
export function sessionJson(): Session {
  return {
    preset: { id: preset.id, name: preset.info.name, modified: preset.modified, info: structuredClone(preset.info) },
    ab: abActive,
    undo: { can: undoStack.length > 0, label: undoStack.at(-1)?.label ?? '' },
    redo: { can: redoStack.length > 0, label: redoStack.at(-1)?.label ?? '' },
    error: '',
    imported: { name: '', lines: [] },
  };
}
export const pushSession = () => emit('values', { session: sessionJson() });

export const record = (before: Omit<Step, 'label'>, key: string, label: string) => {
  const now = performance.now();
  const merge = key !== '' && key === lastKey && now - lastMs < 1500 && undoStack.length > 0;
  lastKey = key;
  lastMs = now;
  redoStack.length = 0;
  if (!merge) undoStack.push({ ...before, label });
  if (undoStack.length > 100) undoStack.shift();
  preset.modified = true;
};
