// Top bar (the reference app's Top Bar): the Preset Browser button, prev/next, the
// preset menu and Save on the left; A/B compare and undo/redo (OpenRig
// extras); mode buttons in the middle (standalone only).
//
// Shortcuts: Cmd/Ctrl+Z undo, Shift+Cmd/Ctrl+Z or Ctrl+Y redo, Cmd/Ctrl+S
// save (straight over a user preset, through the dialog otherwise).
import { useEffect, useRef, useState } from 'react';
import { createPortal } from 'react-dom';
import type { PresetSummary } from '../bridge/types';
import { Confirm } from '../components/Modal';
import { setMode, useMode } from '../state/mode';
import { folderOf, stepPreset } from '../state/presets';
import { useRig } from '../state/rig';
import type { PresetList } from '../state/usePresetList';
import {
  AmpIcon,
  ChevronIcon,
  CopyIcon,
  FolderIcon,
  GearIcon,
  LiveIcon,
  LoopIcon,
  PencilIcon,
  RecordIcon,
  RedoIcon,
  SaveIcon,
  TrashIcon,
  UndoIcon,
} from './icons';
import { Preferences } from './Preferences';
import { SavePresetDialog } from './SavePresetDialog';

const isTyping = (t: EventTarget | null) => t instanceof HTMLElement && (t.isContentEditable || ['INPUT', 'TEXTAREA', 'SELECT'].includes(t.tagName));

const MODE_TIPS: Record<string, string> = {
  rig: 'Rig: build and adjust the signal chain',
  looper: 'Looper: record and layer loops over the rig',
  recorder: 'Recorder: eight tracks, with editing and export',
  live: 'Live: a big stage view driven by a foot controller',
};

export function TopBar({ list, browserOpen, onToggleBrowser }: { list: PresetList; browserOpen: boolean; onToggleBrowser: () => void }) {
  const rig = useRig();
  const standalone = rig.rig?.isStandalone ?? false;
  const mode = useMode();
  const session = rig.rig?.session;
  const [dialog, setDialog] = useState<'save' | 'edit' | null>(null);
  const [menuOpen, setMenuOpen] = useState(false);
  const [confirmDelete, setConfirmDelete] = useState(false);
  const [prefsOpen, setPrefsOpen] = useState(false);
  const nameRef = useRef<HTMLButtonElement>(null);

  const presetId = session?.preset.id ?? '';
  const isUser = presetId.startsWith('user/');
  const order = list.presets.map((p) => p.id);
  const step = (delta: 1 | -1) => {
    const id = stepPreset(order, presetId, delta);
    if (id) void rig.loadPreset(id);
  };

  // Keep the latest state for the window-level shortcut handler.
  const latest = useRef({ rig, session, isUser });
  latest.current = { rig, session, isUser };
  useEffect(() => {
    const onKey = (e: KeyboardEvent) => {
      if (!(e.metaKey || e.ctrlKey) || e.altKey || document.querySelector('.modal-backdrop')) return;
      // The recorder has its own save, undo and clipboard while it has focus.
      if (e.target instanceof Element && e.target.closest('.recorder')) return;
      const { rig: r, session: s, isUser: user } = latest.current;
      const key = e.key.toLowerCase();
      if (key === 's') {
        e.preventDefault();
        if (user && s) void r.savePreset(s.preset.info, true);
        else setDialog('save');
        return;
      }
      if (isTyping(e.target)) return; // leave text editing its own undo
      if ((key === 'z' && e.shiftKey) || (key === 'y' && e.ctrlKey && !e.metaKey)) {
        e.preventDefault();
        r.redo();
      } else if (key === 'z') {
        e.preventDefault();
        r.undo();
      }
    };
    window.addEventListener('keydown', onKey);
    return () => window.removeEventListener('keydown', onKey);
  }, []);

  return (
    <header className="top-bar">
      <div className="top-bar__logo" aria-label="OpenRig">
        <span className="top-bar__logo-mark">◉</span>
        <span className="top-bar__logo-word">OpenRig</span>
      </div>

      <div className="top-bar__group">
        <button
          type="button"
          className={`tool-btn${browserOpen ? ' is-on' : ''}`}
          aria-label="Preset Browser"
          aria-pressed={browserOpen}
          title="Preset Browser: search, filter and load presets"
          onClick={onToggleBrowser}
        >
          <FolderIcon />
        </button>
        <div className="top-bar__preset">
          <button
            type="button"
            className="icon-btn"
            aria-label="Previous preset"
            title="Previous preset"
            disabled={order.length === 0}
            onClick={() => step(-1)}
          >
            <ChevronIcon dir="left" />
          </button>
          <button
            ref={nameRef}
            type="button"
            className={`top-bar__preset-name${menuOpen ? ' is-open' : ''}`}
            aria-haspopup="menu"
            aria-expanded={menuOpen}
            title={session?.preset.info.description || 'Presets'}
            onClick={() => setMenuOpen(!menuOpen)}
          >
            <span className="top-bar__preset-text">{session?.preset.name || 'Untitled'}</span>
            {session?.preset.modified && (
              <span className="top-bar__modified" title="Edited since it was loaded or saved" aria-label="modified">
                ●
              </span>
            )}
            <ChevronIcon dir="down" />
          </button>
          <button type="button" className="icon-btn" aria-label="Next preset" title="Next preset" disabled={order.length === 0} onClick={() => step(1)}>
            <ChevronIcon dir="right" />
          </button>
        </div>
        <button type="button" className="tool-btn" aria-label="Save preset" title="Save preset (⌘S)" onClick={() => setDialog('save')}>
          <SaveIcon />
        </button>
      </div>

      <div className="top-bar__group" aria-label="A/B compare">
        <div className="ab" role="radiogroup" aria-label="Compare slot">
          {(['A', 'B'] as const).map((label, slot) => (
            <button
              key={label}
              type="button"
              role="radio"
              aria-checked={session?.ab === slot}
              className={`ab__btn${session?.ab === slot ? ' is-on' : ''}`}
              title={`Compare: switch to version ${label} of this rig`}
              onClick={() => rig.selectAb(slot as 0 | 1)}
            >
              {label}
            </button>
          ))}
        </div>
        <button
          type="button"
          className="tool-btn tool-btn--text"
          title={session?.ab === 1 ? 'Copy B to A' : 'Copy A to B'}
          aria-label={session?.ab === 1 ? 'Copy B to A' : 'Copy A to B'}
          onClick={rig.copyAb}
        >
          <CopyIcon />
          <span>{session?.ab === 1 ? 'B›A' : 'A›B'}</span>
        </button>
      </div>

      <div className="top-bar__group">
        <button
          type="button"
          className="tool-btn"
          aria-label={session?.undo.can ? `Undo ${session.undo.label}` : 'Undo'}
          title={session?.undo.can ? `Undo ${session.undo.label} (⌘Z)` : 'Nothing to undo'}
          disabled={!session?.undo.can}
          onClick={rig.undo}
        >
          <UndoIcon />
        </button>
        <button
          type="button"
          className="tool-btn"
          aria-label={session?.redo.can ? `Redo ${session.redo.label}` : 'Redo'}
          title={session?.redo.can ? `Redo ${session.redo.label} (⇧⌘Z)` : 'Nothing to redo'}
          disabled={!session?.redo.can}
          onClick={rig.redo}
        >
          <RedoIcon />
        </button>
      </div>

      <div className="top-bar__spacer" />
      {standalone && (
        <nav className="top-bar__modes" aria-label="Mode">
          {(['rig', 'looper', 'recorder', 'live'] as const).map((m) => (
            <button
              key={m}
              type="button"
              className={`mode-btn${mode === m ? ' is-on' : ''}`}
              aria-pressed={mode === m}
              title={MODE_TIPS[m]}
              onClick={() => setMode(m)}
            >
              {m === 'rig' ? <AmpIcon /> : m === 'looper' ? <LoopIcon /> : m === 'recorder' ? <RecordIcon /> : <LiveIcon />}
              {m === 'rig' ? 'Rig' : m === 'looper' ? 'Looper' : m === 'recorder' ? 'Recorder' : 'Live'}
            </button>
          ))}
        </nav>
      )}
      <button
        type="button"
        className="tool-btn"
        aria-label="Preferences"
        title="Preferences: audio and MIDI devices, cab link, tempo"
        onClick={() => setPrefsOpen(true)}
      >
        <GearIcon />
      </button>
      {prefsOpen && <Preferences onClose={() => setPrefsOpen(false)} />}
      {rig.lastError && (
        <div className="top-bar__error" role="alert" title={rig.lastError}>
          {rig.lastError}
        </div>
      )}

      {menuOpen && nameRef.current && (
        <PresetMenu
          anchor={nameRef.current}
          presets={list.presets}
          currentId={presetId}
          canDelete={isUser}
          onPick={(id) => void rig.loadPreset(id)}
          onEdit={() => setDialog('edit')}
          onDelete={() => setConfirmDelete(true)}
          onSave={() => setDialog('save')}
          onClose={() => setMenuOpen(false)}
        />
      )}
      {dialog && session && (
        <SavePresetDialog title={dialog === 'edit' ? 'Preset Info' : 'Save Preset'} vocabulary={list.vocabulary} onClose={() => setDialog(null)} />
      )}
      {confirmDelete && session && (
        <Confirm
          title="Delete Preset"
          message={
            <>
              Delete <strong>{session.preset.name}</strong>? This removes the file from your presets folder. The rig stays loaded.
            </>
          }
          confirmLabel="Delete"
          danger
          onConfirm={() => void rig.deletePreset(presetId)}
          onClose={() => setConfirmDelete(false)}
        />
      )}
    </header>
  );
}

// The drop-down under the preset name (the reference app 7.1): every preset by
// folder, then Edit, Delete and Save for the loaded one.
function PresetMenu({
  anchor,
  presets,
  currentId,
  canDelete,
  onPick,
  onEdit,
  onDelete,
  onSave,
  onClose,
}: {
  anchor: HTMLElement;
  presets: PresetSummary[];
  currentId: string;
  canDelete: boolean;
  onPick: (id: string) => void;
  onEdit: () => void;
  onDelete: () => void;
  onSave: () => void;
  onClose: () => void;
}) {
  const ref = useRef<HTMLDivElement>(null);
  useEffect(() => {
    const close = (e: Event) => {
      if (!ref.current?.contains(e.target as Node) && !anchor.contains(e.target as Node)) onClose();
    };
    const onKey = (e: KeyboardEvent) => e.key === 'Escape' && onClose();
    window.addEventListener('pointerdown', close, true);
    window.addEventListener('keydown', onKey);
    ref.current?.querySelector<HTMLElement>('.is-current')?.scrollIntoView({ block: 'center' });
    return () => {
      window.removeEventListener('pointerdown', close, true);
      window.removeEventListener('keydown', onKey);
    };
  }, [anchor, onClose]);

  const groups = new Map<string, PresetSummary[]>();
  for (const p of presets) {
    const f = folderOf(p.id);
    groups.set(f, [...(groups.get(f) ?? []), p]);
  }
  const rect = anchor.getBoundingClientRect();
  const act = (fn: () => void) => () => {
    fn();
    onClose();
  };

  return createPortal(
    <div className="menu preset-menu" ref={ref} role="menu" style={{ left: rect.left, top: rect.bottom + 6, minWidth: Math.max(260, rect.width) }}>
      <div className="preset-menu__list">
        {[...groups].map(([folder, items]) => (
          <div key={folder} role="group" aria-label={folder}>
            <div className="menu__heading">{folder.replace(/\//g, ' › ')}</div>
            {items.map((p) => (
              <button
                key={p.id}
                type="button"
                role="menuitemradio"
                aria-checked={p.id === currentId}
                className={`menu__item${p.id === currentId ? ' is-current' : ''}`}
                onClick={act(() => onPick(p.id))}
              >
                {p.name}
              </button>
            ))}
          </div>
        ))}
      </div>
      <div className="preset-menu__actions">
        <button type="button" className="btn btn--small btn--icon" title="Rename this preset or change its description and tags" onClick={act(onEdit)}>
          <PencilIcon />
          Edit
        </button>
        <button
          type="button"
          className="btn btn--small btn--icon"
          disabled={!canDelete}
          title={canDelete ? 'Delete this preset from your library' : "Factory presets can't be deleted"}
          onClick={act(onDelete)}
        >
          <TrashIcon />
          Delete
        </button>
        <button type="button" className="btn btn--small btn--accent btn--icon" title="Save the rig as it is now (⌘S)" onClick={act(onSave)}>
          <SaveIcon />
          Save
        </button>
      </div>
    </div>,
    document.body,
  );
}
