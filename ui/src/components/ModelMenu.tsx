// One model's settings on their own (the reference app manual §3.2, §3.10):
// copy and paste between instances of the same model, and presets for a
// single pedal, amp, cab or rack unit. Shared by the Gear View and chain
// context menus.
import { useEffect, useState, useSyncExternalStore } from 'react';
import { backend } from '../bridge/backend';
import type { NodeInfo } from '../bridge/types';
import type { MenuItem } from './ContextMenu';
import { Modal } from './Modal';
import { SaveIcon, TrashIcon } from '../views/icons';

interface Store {
  clipboardType: string; // the model whose settings were copied
  dialog: { id: number; type: string; name: string } | null;
}

let store: Store = { clipboardType: '', dialog: null };
const listeners = new Set<() => void>();
const update = (change: Partial<Store>) => {
  store = { ...store, ...change };
  listeners.forEach((fn) => fn());
};
const subscribe = (fn: () => void) => {
  listeners.add(fn);
  return () => listeners.delete(fn);
};

// Call in a component that builds menus, so Paste enables after a copy.
export function useModelClipboard(): string {
  return useSyncExternalStore(subscribe, () => store.clipboardType);
}

export function modelMenuItems(node: NodeInfo, clipboardType: string): MenuItem[] {
  return [
    {
      label: 'Copy Settings',
      action: () => void backend.invoke('copyNode', { node: node.id }).then((r) => r.ok && update({ clipboardType: String(r.type) })),
    },
    { label: 'Paste Settings', disabled: clipboardType !== node.type, action: () => void backend.invoke('pasteNode', { node: node.id }) },
    { label: `${node.name} Presets…`, action: () => update({ dialog: { id: node.id, type: node.type, name: node.name } }) },
  ];
}

// Rendered once, by the app.
export function ModelPresetsDialog() {
  const { dialog } = useSyncExternalStore(subscribe, () => store);
  const [presets, setPresets] = useState<string[]>([]);
  const [name, setName] = useState('');
  const [error, setError] = useState('');
  const type = dialog?.type;
  useEffect(() => {
    setPresets([]);
    setName('');
    setError('');
    if (type) void backend.invoke('modelPresets', { type }).then((r) => r.ok && setPresets(r.presets as string[]));
  }, [type, dialog?.id]);
  if (!dialog) return null;
  const close = () => update({ dialog: null });
  const done = (r: { ok: boolean; error?: string; presets?: unknown }) => {
    setError(r.ok ? '' : (r.error ?? 'That didn’t work'));
    if (r.ok && Array.isArray(r.presets)) setPresets(r.presets as string[]);
    return r.ok;
  };
  const save = () =>
    void backend.invoke('modelPresetSave', { node: dialog.id, name }).then((r) => {
      if (done(r)) setName('');
    });
  return (
    <Modal
      title={`${dialog.name} Presets`}
      onClose={close}
      footer={
        <button type="button" className="btn btn--accent" onClick={close}>
          Done
        </button>
      }
    >
      <div className="model-presets">
        <form
          className="model-presets__save"
          onSubmit={(e) => {
            e.preventDefault();
            save();
          }}
        >
          <input
            className="field"
            aria-label="Preset name"
            placeholder="Save the current settings as…"
            maxLength={60}
            value={name}
            onChange={(e) => setName(e.target.value)}
          />
          <button type="submit" className="btn btn--icon" disabled={!name.trim()} title="Save this unit's current settings under that name">
            <SaveIcon />
            Save
          </button>
        </form>
        {error && (
          <p className="model-presets__error" role="alert">
            {error}
          </p>
        )}
        {presets.length === 0 ? (
          <p className="model-presets__empty">No presets for this model yet. They apply to any {dialog.name}, in any rig.</p>
        ) : (
          <ul className="model-presets__list">
            {presets.map((p) => (
              <li key={p}>
                <button
                  type="button"
                  className="model-presets__load"
                  title="Load these settings"
                  onClick={() => void backend.invoke('modelPresetLoad', { node: dialog.id, name: p }).then((r) => done(r) && close())}
                >
                  {p}
                </button>
                <button
                  type="button"
                  className="icon-btn"
                  aria-label={`Delete ${p}`}
                  title="Delete these saved settings"
                  onClick={() => void backend.invoke('modelPresetDelete', { type: dialog.type, name: p }).then(done)}
                >
                  <TrashIcon />
                </button>
              </li>
            ))}
          </ul>
        )}
      </div>
    </Modal>
  );
}
