// Rig state shared by the whole UI: the latest snapshot from C++, merged
// with the value diffs it streams, plus the actions that send commands.
import { createContext, useCallback, useContext, useEffect, useMemo, useReducer, useState, type ReactNode } from 'react';
import { backend } from '../bridge/backend';
import type {
  ChainType,
  CommandResult,
  GearInfo,
  ImportReport,
  NodeInfo,
  PresetInfo,
  PresetSummary,
  RigSnapshot,
  Session,
  TagVocabulary,
  ValuesEvent,
} from '../bridge/types';

export type Selection =
  { kind: 'node'; id: number } | { kind: 'zone'; zone: string } | { kind: 'tuner' } | { kind: 'mixer' } | { kind: 'input' } | { kind: 'output' };

interface State {
  rig: RigSnapshot | null;
  gear: GearInfo[];
}

type Action = { type: 'snapshot'; rig: RigSnapshot } | { type: 'gear'; gear: GearInfo[] } | { type: 'values'; values: ValuesEvent };

export function applyValues(rig: RigSnapshot, values: ValuesEvent): RigSnapshot {
  let nodes = rig.nodes;
  if (values.nodes) {
    nodes = { ...nodes };
    for (const [id, change] of Object.entries(values.nodes)) {
      const node = nodes[id];
      if (!node) continue;
      const next: NodeInfo = { ...node };
      if (change.bypass !== undefined) next.bypass = change.bypass;
      if (change.params) next.params = node.params.map((p) => (p.id in change.params! ? { ...p, value: change.params![p.id]! } : p));
      if (change.status) next.status = { ...node.status, ...change.status };
      nodes[id] = next;
    }
  }
  let globals = rig.globals;
  if (values.globals) globals = globals.map((g) => (g.id in values.globals! ? { ...g, value: values.globals![g.id]! } : g));
  const session = values.session ? (mergeDeep(rig.session, values.session) as Session) : rig.session;
  return { ...rig, nodes, globals, session, latency: values.latency ?? rig.latency, tempo: values.tempo ?? rig.tempo };
}

// The C++ side sends only what changed, nested; arrays come whole.
export function mergeDeep(base: unknown, change: unknown): unknown {
  if (!isPlainObject(base) || !isPlainObject(change)) return change;
  const out: Record<string, unknown> = { ...base };
  for (const [k, v] of Object.entries(change)) out[k] = mergeDeep(base[k], v);
  return out;
}

const isPlainObject = (v: unknown): v is Record<string, unknown> => typeof v === 'object' && v !== null && !Array.isArray(v);

function reducer(state: State, action: Action): State {
  switch (action.type) {
    case 'snapshot':
      return { ...state, rig: action.rig };
    case 'gear':
      return { ...state, gear: action.gear };
    case 'values':
      return state.rig ? { ...state, rig: applyValues(state.rig, action.values) } : state;
  }
}

export interface RigApi {
  rig: RigSnapshot | null;
  gear: GearInfo[];
  selection: Selection;
  select(selection: Selection): void;
  node(id: number): NodeInfo | undefined;
  zoneOf(id: number): string | undefined;
  setParam(node: number, param: string, value: number): void;
  setBypass(node: number, bypass: boolean): void;
  setGlobal(id: string, value: number): void;
  gesture(id: string, begin: boolean): void;
  resetNode(node: number): void;
  browseFile(node: number): void;
  clearFile(node: number): void;
  addGear(zone: string, type: string, index?: number): Promise<CommandResult>;
  replaceGear(node: number, type: string): Promise<CommandResult>;
  removeGear(node: number): Promise<CommandResult>;
  moveGear(node: number, zone: string, index?: number): Promise<CommandResult>;
  // Routing (M7).
  setChainType(type: ChainType): Promise<CommandResult>;
  mixer: NodeInfo | undefined;
  // Presets, A/B and undo (M5).
  listPresets(): Promise<{ presets: PresetSummary[]; vocabulary: TagVocabulary }>;
  loadPreset(id: string): Promise<CommandResult>;
  savePreset(info: PresetInfo, overwrite: boolean): Promise<CommandResult>;
  deletePreset(id: string): Promise<CommandResult>;
  importPreset(): void;
  exportPreset(): void;
  undo(): void;
  redo(): void;
  selectAb(slot: 0 | 1): void;
  copyAb(): void;
  // Bumped whenever the preset list may have changed (save, delete, import).
  presetsVersion: number;
  lastError: string;
  // The report of the last translated import, until it's dismissed.
  importReport: ImportReport | null;
  dismissImportReport(): void;
}

const RigContext = createContext<RigApi | null>(null);

export function RigProvider({ children }: { children: ReactNode }) {
  const [state, dispatch] = useReducer(reducer, { rig: null, gear: [] });
  const [selection, select] = useState<Selection>({ kind: 'zone', zone: 'b0.amp' });
  const [lastError, setLastError] = useState('');
  const [presetsVersion, setPresetsVersion] = useState(0);
  const [importReport, setImportReport] = useState<ImportReport | null>(null);

  useEffect(() => {
    const offRig = backend.on('rig', (p) => dispatch({ type: 'snapshot', rig: p as RigSnapshot }));
    const offValues = backend.on('values', (p) => dispatch({ type: 'values', values: p as ValuesEvent }));
    void backend.invoke('getState').then((r) => {
      if (!r.ok) return;
      dispatch({ type: 'gear', gear: r.gear as GearInfo[] });
      dispatch({ type: 'snapshot', rig: r.rig as RigSnapshot });
    });
    return () => {
      offRig();
      offValues();
    };
  }, []);

  // Start on the amp, like the reference app. When the selected block goes away (a
  // preset loaded, an undo), go back to the amp.
  useEffect(() => {
    if (!state.rig) return;
    const gone = selection.kind === 'node' && !state.rig.nodes[String(selection.id)];
    if (!gone && (selection.kind !== 'zone' || selection.zone !== 'b0.amp')) return;
    const amp = state.rig.zones.find((z) => z.id === 'b0.amp')?.nodes[0];
    if (amp !== undefined) select({ kind: 'node', id: amp });
    else if (gone) select({ kind: 'zone', zone: 'b0.amp' });
  }, [state.rig, selection]);

  // An import (or any load) changes the current preset: refresh lists.
  const presetId = state.rig?.session?.preset.id ?? '';
  useEffect(() => setPresetsVersion((v) => v + 1), [presetId]);

  // Errors from file dialogs arrive with the session.
  const asyncError = state.rig?.session?.error ?? '';
  useEffect(() => {
    if (asyncError) setLastError(asyncError);
  }, [asyncError]);

  // So does the report of a translated import. It's sent once: keep it.
  const imported = state.rig?.session?.imported;
  useEffect(() => {
    if (imported?.name) setImportReport(imported);
  }, [imported]);

  const run = useCallback(async (command: string, args: Record<string, unknown>) => {
    const result = await backend.invoke(command, args);
    setLastError(result.ok ? '' : (result.error ?? 'Something went wrong'));
    return result;
  }, []);

  const api = useMemo<RigApi>(() => {
    const rig = state.rig;
    const zoneOf = (id: number) => rig?.zones.find((z) => z.nodes.includes(id))?.id;
    return {
      rig,
      gear: state.gear,
      selection,
      select,
      lastError,
      importReport,
      dismissImportReport: () => setImportReport(null),
      node: (id) => rig?.nodes[String(id)],
      zoneOf,
      setParam(node, param, value) {
        dispatch({ type: 'values', values: { nodes: { [String(node)]: { params: { [param]: value } } } } });
        void backend.invoke('setParam', { node, param, value });
      },
      setBypass(node, bypass) {
        dispatch({ type: 'values', values: { nodes: { [String(node)]: { bypass } } } });
        void backend.invoke('setBypass', { node, bypass });
      },
      setGlobal(id, value) {
        dispatch({ type: 'values', values: { globals: { [id]: value } } });
        void backend.invoke('setGlobal', { id, value });
      },
      gesture(id, begin) {
        void backend.invoke(begin ? 'beginGesture' : 'endGesture', { id });
      },
      resetNode: (node) => void run('resetNode', { node }),
      browseFile: (node) => void run('browseFile', { node }),
      clearFile: (node) => void run('clearFile', { node }),
      async addGear(zone, type, index) {
        const r = await run('addGear', { zone, type, index: index ?? -1 });
        if (r.ok && typeof r.node === 'number') select({ kind: 'node', id: r.node });
        return r;
      },
      async replaceGear(node, type) {
        const r = await run('replaceGear', { node, type });
        if (r.ok && typeof r.node === 'number') select({ kind: 'node', id: r.node });
        return r;
      },
      async removeGear(node) {
        const zone = zoneOf(node);
        const r = await run('removeGear', { node });
        if (r.ok && zone) select({ kind: 'zone', zone });
        return r;
      },
      moveGear: (node, zone, index) => run('moveGear', { node, zone, index: index ?? -1 }),
      setChainType: (type) => run('setChainType', { type }),
      mixer: rig?.mixer ? rig.nodes[String(rig.mixer.id)] : undefined,
      async listPresets() {
        const r = await backend.invoke('listPresets');
        return {
          presets: (r.presets as PresetSummary[] | undefined) ?? [],
          vocabulary: (r.vocabulary as TagVocabulary | undefined) ?? { instrument: [], style: [], character: [] },
        };
      },
      loadPreset: (id) => run('loadPreset', { id }),
      async savePreset(info, overwrite) {
        const r = await run('savePreset', { info, overwrite });
        if (r.ok) setPresetsVersion((v) => v + 1);
        return r;
      },
      async deletePreset(id) {
        const r = await run('deletePreset', { id });
        if (r.ok) setPresetsVersion((v) => v + 1);
        return r;
      },
      importPreset: () => void run('importPreset', {}),
      exportPreset: () => void run('exportPreset', {}),
      undo: () => void backend.invoke('undo'),
      redo: () => void backend.invoke('redo'),
      selectAb: (slot) => void run('selectAb', { slot }),
      copyAb: () => void run('copyAb', {}),
      presetsVersion,
    };
  }, [state, selection, lastError, importReport, run, presetsVersion]);

  return <RigContext.Provider value={api}>{children}</RigContext.Provider>;
}

export function useRig(): RigApi {
  const api = useContext(RigContext);
  if (!api) throw new Error('useRig outside RigProvider');
  return api;
}
