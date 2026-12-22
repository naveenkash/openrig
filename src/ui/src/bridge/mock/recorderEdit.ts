// Editing the recorder's clips.
import type { RecClip } from '../types';
import { commands } from './host';
import {
  recChanged,
  recClipboard,
  recCopy,
  recFind,
  recNewClipId,
  recPlace,
  recProject,
  recPushUndo,
  recRemove,
  recSnapshot,
  recSources,
} from './recorderProject';

commands.recorderEdit = (a) => {
  const ids = (Array.isArray(a.clips) ? a.clips : []).map(Number);
  const found = recFind(Number(a.clip));
  if (a.op === 'copy') {
    const picked = ids.map(recFind).filter((x): x is { k: number; c: RecClip } => !!x);
    if (!picked.length) return { ok: false, error: 'Nothing selected to copy' };
    const first = Math.min(...picked.map((p) => p.c.start));
    const top = Math.min(...picked.map((p) => p.k));
    recCopy(picked.map((p) => ({ ...p.c, start: p.c.start - first, rel: p.k - top })));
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
        const right = { ...found.c, id: recNewClipId(), start: at, offset: found.c.offset + left.length, length: found.c.length - left.length, fadeIn: 0 };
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
  recPushUndo(before, label);
  recChanged();
  return { ok: true };
};
