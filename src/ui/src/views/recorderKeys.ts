// The recorder's keys, for its page and for its controls in the Bottom Bar:
// Space play/stop, R record, Return rewind, S split, L loop, ⌘Z/⇧⌘Z,
// ⌘C/⌘X/⌘V/⌘D, Delete.
import type { KeyboardEvent as ReactKeyboardEvent } from 'react';
import { backend } from '../bridge/backend';
import type { RecProject } from '../bridge/types';
import { metersNow } from '../state/meters';
import { clipAt, rec, recorderStore, report } from '../state/recorder';

function isTyping(t: EventTarget | null) {
  if (t instanceof HTMLInputElement) return t.type !== 'range';
  return t instanceof HTMLElement && (t.tagName === 'TEXTAREA' || t.tagName === 'SELECT' || t.isContentEditable);
}

export function onRecorderKeys(e: ReactKeyboardEvent, project: RecProject) {
  if (isTyping(e.target)) return;
  const { selection } = recorderStore();
  const position = metersNow().recorder?.position ?? 0;
  const key = e.key.toLowerCase();
  const mod = e.metaKey || e.ctrlKey;
  const done = () => {
    e.preventDefault();
    e.stopPropagation();
  };
  if (mod) {
    if (key === 'z') void (e.shiftKey ? rec.redo() : rec.undo()).then(report);
    else if (key === 'c') void rec.edit('copy', { clips: selection }).then(report);
    else if (key === 'x') void rec.edit('cut', { clips: selection }).then(report);
    else if (key === 'v') void rec.edit('paste', { track: project.selected, at: position }).then(report);
    else if (key === 'd') selection.forEach((clip) => void rec.edit('duplicate', { clip }).then(report));
    else if (key === 's') void backend.invoke('recorderSave', { as: e.shiftKey }).then(report);
    else return;
    return done();
  }
  // Return on a button presses it.
  if (key === 'enter' && e.target instanceof HTMLButtonElement) return;
  if (key === ' ') void rec.transport('playStop').then(report);
  else if (key === 'r') void rec.transport('record').then(report);
  else if (key === 'enter' || key === 'home') void rec.transport('rewind').then(report);
  else if (key === 'l') void rec.set({ loop: { ...project.loop, on: !project.loop.on } }).then(report);
  else if (key === 'delete' || key === 'backspace') void rec.edit('delete', { clips: selection }).then(report);
  else if (key === 's') {
    // Split the selected clips at the playhead, or the clip under it.
    const clips = selection.length ? selection : [clipAt(project, project.selected, position)?.id].filter((x): x is number => x !== undefined);
    clips.forEach((clip) => void rec.edit('split', { clip, at: position }));
  } else return;
  done();
}
