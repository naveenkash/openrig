// Top bar (the reference app's Top Bar): the Preset Browser button, prev/next, the
// preset menu, Save and Share on the left, with the preset's number in Looper
// and Live; A/B compare and undo/redo (OpenRig
// extras); mode buttons (standalone only) and
// the settings menu on the right.
//
// Shortcuts: Cmd/Ctrl+Z undo, Shift+Cmd/Ctrl+Z or Ctrl+Y redo, Cmd/Ctrl+S
// save (straight over a user preset, through the dialog otherwise).
import { btnClass, iconBtnClass, menuClass, menuHeadingClass, menuItemClass, toolBtnClass, topBarGroupClass, frameClass } from '../ui/classes';
import { useEffect, useRef, useState } from 'react';
import { createPortal } from 'react-dom';
import type { PresetSummary } from '../bridge/types';
import { Confirm } from '../components/Modal';
import { setMode, useMode } from '../state/mode';
import { useMidi } from '../state/midi';
import { folderOf, padNumber, programOf, stepPreset } from '../state/presets';
import { useRig } from '../state/rig';
import { openToneMatch } from '../state/toneMatch';
import type { PresetList } from '../state/usePresetList';
import {
  AmpIcon,
  ChevronIcon,
  CopyIcon,
  FolderIcon,
  ExportIcon,
  LiveIcon,
  LoopIcon,
  MatchIcon,
  PencilIcon,
  RecordIcon,
  RedoIcon,
  SaveIcon,
  TrashIcon,
  UndoIcon,
} from '../components/icons';
import { SettingsMenu } from './SettingsMenu';
import { SavePresetDialog } from './SavePresetDialog';

const isTyping = (t: EventTarget | null) => t instanceof HTMLElement && (t.isContentEditable || ['INPUT', 'TEXTAREA', 'SELECT'].includes(t.tagName));

const MODE_NAMES = { rig: 'Rig', looper: 'Looper', recorder: 'Recorder', live: 'Live' };

const MODE_TIPS: Record<string, string> = {
  rig: 'Rig: build and adjust the signal chain',
  looper: 'Looper: record and layer loops over the rig',
  recorder: 'Recorder: eight tracks, with editing and export',
  live: 'Live: a big stage view driven by a foot controller',
};

const barClass = `[grid-column:1_/_-1] [grid-row:1] ${frameClass} flex items-center gap-14 py-0 px-12 [border-bottom:1px_solid_#000] [box-shadow:var(--bevel),0_2px_6px_rgba(0,0,0,0.5)] relative z-3 [@media_(max-width:_1215px)]:gap-10`;

export function TopBar({ list, browserOpen, onToggleBrowser }: { list: PresetList; browserOpen: boolean; onToggleBrowser: () => void }) {
  const rig = useRig();
  const standalone = rig.rig?.isStandalone ?? false;
  const session = rig.rig?.session;
  const [dialog, setDialog] = useState<'save' | 'edit' | null>(null);
  const [menuOpen, setMenuOpen] = useState(false);
  const [confirmDelete, setConfirmDelete] = useState(false);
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
    <header className={barClass}>
      <div
        className="font-display font-extrabold text-[19px] tracking-[0.06em] uppercase flex items-center gap-7 [background:linear-gradient(#fdfbf6,#a9a59c)] [-webkit-background-clip:text] [&&]:[background-clip:text] text-transparent"
        aria-label="OpenRig"
      >
        <span className="size-14 rounded-[50%] text-[length:0] [background:radial-gradient(circle_at_40%_35%,#fff2c4,var(--path)_45%,#8f6410)] [box-shadow:0_0_10px_rgba(242,193,78,0.55),inset_0_-1px_1px_rgba(0,0,0,0.4)]">
          ◉
        </span>
        <span className="[@media_(max-width:_1215px)]:hidden">OpenRig</span>
      </div>

      <div className={topBarGroupClass}>
        <PresetNumber presetId={presetId} />
        <button
          type="button"
          className={`${toolBtnClass} ${browserOpen ? 'is-on' : ''}`}
          aria-label="Preset Browser"
          aria-pressed={browserOpen}
          title="Preset Browser: search, filter and load presets"
          onClick={onToggleBrowser}
        >
          <FolderIcon />
        </button>
        <div className="flex items-center gap-2 [background:linear-gradient(#08090a,#111215)] [border:1px_solid_#000] rounded-[6px] py-2 px-3 w-[clamp(240px,24vw,400px)] [box-shadow:var(--recess)] [@media_(max-width:_1215px)]:w-[clamp(200px,24vw,300px)]">
          <button
            type="button"
            className={iconBtnClass}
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
            className={`flex-1 min-w-0 h-26 flex items-center justify-center gap-6 [background:none] border-0 rounded-[4px] cursor-pointer py-0 px-6 font-semibold tracking-[0.02em] text-[#f4e3b5] [text-shadow:0_0_10px_rgba(242,193,78,0.35)] [transition:background-color_0.15s] [&&]:hover:[background:rgba(255,255,255,0.05)] [&.is-open]:[background:rgba(255,255,255,0.05)] [&_svg]:flex-none [&_svg]:text-muted ${menuOpen ? 'is-open' : ''}`}
            aria-haspopup="menu"
            aria-expanded={menuOpen}
            title={session?.preset.info.description || 'Presets'}
            onClick={() => setMenuOpen(!menuOpen)}
          >
            <span data-preset-name className="truncate">
              {session?.preset.name || 'Untitled'}
            </span>
            {session?.preset.modified && (
              <span
                className="flex-none text-[8px] text-path [text-shadow:0_0_6px_rgba(242,193,78,0.8)]"
                title="Edited since it was loaded or saved"
                aria-label="modified"
              >
                ●
              </span>
            )}
            <ChevronIcon dir="down" />
          </button>
          <button type="button" className={iconBtnClass} aria-label="Next preset" title="Next preset" disabled={order.length === 0} onClick={() => step(1)}>
            <ChevronIcon dir="right" />
          </button>
        </div>
        <button type="button" className={toolBtnClass} aria-label="Save preset" title="Save preset (⌘S)" onClick={() => setDialog('save')}>
          <SaveIcon />
        </button>
        <button
          type="button"
          className={toolBtnClass}
          aria-label="Share preset"
          title="Share: save the rig as a preset file to send to someone"
          onClick={rig.exportPreset}
        >
          <ExportIcon />
        </button>
        <button
          type="button"
          className={toolBtnClass}
          aria-label="Match a recording"
          title="Match a recording: set the rig up to sound like a guitar you recorded"
          onClick={() => void openToneMatch()}
        >
          <MatchIcon />
        </button>
      </div>

      <div className={topBarGroupClass} aria-label="A/B compare">
        <div className="ab flex gap-2 [background:var(--well)] rounded-[6px] p-2 [box-shadow:var(--recess)]" role="radiogroup" aria-label="Compare slot">
          {(['A', 'B'] as const).map((label, slot) => (
            <button
              key={label}
              type="button"
              role="radio"
              aria-checked={session?.ab === slot}
              className={`w-28 h-24 border-0 rounded-[4px] [background:none] cursor-pointer text-muted font-display font-extrabold text-[15px] tracking-[0.04em] [transition:color_0.15s] hover:text-ink [&.is-on]:text-[#1c1503] [&.is-on]:[background:linear-gradient(#f7d27a,#dca52b)] [&.is-on]:[box-shadow:inset_0_1px_0_rgba(255,255,255,0.45),0_1px_3px_rgba(0,0,0,0.6),0_0_8px_rgba(242,193,78,0.3)] ${session?.ab === slot ? 'is-on' : ''}`}
              title={`Compare: switch to version ${label} of this rig`}
              onClick={() => rig.selectAb(slot as 0 | 1)}
            >
              {label}
            </button>
          ))}
        </div>
        <button
          type="button"
          className={`${toolBtnClass} is-text`}
          title={session?.ab === 1 ? 'Copy B to A' : 'Copy A to B'}
          aria-label={session?.ab === 1 ? 'Copy B to A' : 'Copy A to B'}
          onClick={rig.copyAb}
        >
          <CopyIcon />
          <span>{session?.ab === 1 ? 'B›A' : 'A›B'}</span>
        </button>
      </div>

      <UndoButtons />

      <div className="flex-1" />
      {standalone && <ModeButtons />}
      <SettingsMenu standalone={standalone} />
      {rig.lastError && (
        <div className="truncate text-[#ffd0d0] bg-[#3f1414] [border:1px_solid_#7a2525] rounded-[5px] py-3 px-8 max-w-340" role="alert" title={rig.lastError}>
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

function UndoButtons() {
  const rig = useRig();
  const session = rig.rig?.session;
  return (
    <div className={topBarGroupClass}>
      <button
        type="button"
        className={toolBtnClass}
        aria-label={session?.undo.can ? `Undo ${session.undo.label}` : 'Undo'}
        title={session?.undo.can ? `Undo ${session.undo.label} (⌘Z)` : 'Nothing to undo'}
        disabled={!session?.undo.can}
        onClick={rig.undo}
      >
        <UndoIcon />
      </button>
      <button
        type="button"
        className={toolBtnClass}
        aria-label={session?.redo.can ? `Redo ${session.redo.label}` : 'Redo'}
        title={session?.redo.can ? `Redo ${session.redo.label} (⇧⌘Z)` : 'Nothing to redo'}
        disabled={!session?.redo.can}
        onClick={rig.redo}
      >
        <RedoIcon />
      </button>
    </div>
  );
}

function ModeButtons() {
  const mode = useMode();
  return (
    <nav className="flex gap-2 [background:var(--well)] rounded-[6px] p-3 [box-shadow:var(--recess)]" aria-label="Mode">
      {(['rig', 'looper', 'recorder', 'live'] as const).map((m) => (
        <button
          key={m}
          type="button"
          className={`[background:none] border-0 py-5 px-13 rounded-[4px] cursor-pointer text-muted font-display font-semibold text-[14px] tracking-[0.06em] uppercase inline-flex items-center gap-6 [&_svg]:size-14 [&_svg]:flex-none [&_svg]:opacity-80 [&.is-on]:[&_svg]:text-path [&.is-on]:[&_svg]:opacity-100 [&.is-on]:[background:linear-gradient(#3a3d45,#2a2c32)] [&.is-on]:text-ink [&.is-on]:[box-shadow:inset_0_1px_0_rgba(255,255,255,0.1),0_1px_2px_rgba(0,0,0,0.6)] disabled:opacity-35 disabled:cursor-default [@media_(max-width:_1215px)]:py-5 [@media_(max-width:_1215px)]:px-8 [@media_(max-width:_1215px)]:text-[13px] ${mode === m ? 'is-on' : ''}`}
          aria-label={MODE_NAMES[m]}
          aria-pressed={mode === m}
          title={MODE_TIPS[m]}
          onClick={() => setMode(m)}
        >
          {m === 'rig' ? <AmpIcon /> : m === 'looper' ? <LoopIcon /> : m === 'recorder' ? <RecordIcon /> : <LiveIcon />}
          <span className="[@media_(max-width:_1080px)]:not-in-[.is-on]:hidden">{MODE_NAMES[m]}</span>
        </button>
      ))}
    </nav>
  );
}

// The loaded preset's place in the Program Change table, which is what a foot
// controller calls it by: shown where one is likely in use.
function PresetNumber({ presetId }: { presetId: string }) {
  const mode = useMode();
  const { programs } = useMidi().state;
  if (mode !== 'looper' && mode !== 'live') return null;
  const program = programOf(programs, presetId);
  return (
    <span
      className="grid place-items-center min-w-46 h-30 px-6 rounded-[6px] font-display text-[15px] font-bold tabular-nums text-[#ffc44d] [background:var(--well)] [box-shadow:var(--recess)]"
      aria-label="Preset number"
      title={program === null ? 'This preset has no number: give it one under Settings › Program Change' : 'The number a foot controller calls this preset by'}
    >
      {program === null ? '–' : padNumber(program)}
    </span>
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
    <div
      className={`menu ${menuClass} [&&]:p-0 flex flex-col max-w-360`}
      ref={ref}
      role="menu"
      style={{ left: rect.left, top: rect.bottom + 6, minWidth: Math.max(260, rect.width) }}
    >
      <div className="max-h-[min(60vh,520px)] overflow-y-auto p-4">
        {[...groups].map(([folder, items]) => (
          <div key={folder} role="group" aria-label={folder}>
            <div className={menuHeadingClass}>{folder.replace(/\//g, ' › ')}</div>
            {items.map((p) => (
              <button
                key={p.id}
                type="button"
                role="menuitemradio"
                aria-checked={p.id === currentId}
                className={`${menuItemClass} ${p.id === currentId ? 'is-current' : ''}`}
                onClick={act(() => onPick(p.id))}
              >
                {p.name}
              </button>
            ))}
          </div>
        ))}
      </div>
      <div className="flex justify-end gap-6 p-8 [border-top:1px_solid_#000] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.05)]">
        <button type="button" className={`${btnClass} is-small is-icon`} title="Rename this preset or change its description and tags" onClick={act(onEdit)}>
          <PencilIcon />
          Edit
        </button>
        <button
          type="button"
          className={`${btnClass} is-small is-icon`}
          disabled={!canDelete}
          title={canDelete ? 'Delete this preset from your library' : "Factory presets can't be deleted"}
          onClick={act(onDelete)}
        >
          <TrashIcon />
          Delete
        </button>
        <button type="button" className={`${btnClass} is-small is-accent is-icon`} title="Save the rig as it is now (⌘S)" onClick={act(onSave)}>
          <SaveIcon />
          Save
        </button>
      </div>
    </div>,
    document.body,
  );
}
