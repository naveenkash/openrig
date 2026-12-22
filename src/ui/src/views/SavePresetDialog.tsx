// Save Preset and Preset Info (the reference app's save window and the preset menu's
// EDIT): name, author, description and the browser's tags. "Save" updates
// the loaded user preset (renaming its file if the name changed); a
// factory preset is never changed, so saving one makes a user copy.
import { btnClass, fieldClass, formLabelClass, formRowClass, segBtnClass, segClass } from '../ui/classes';
import { useState, type FormEvent } from 'react';
import type { PresetInfo, TagVocabulary } from '../bridge/types';
import { Modal } from '../components/Modal';
import { useRig } from '../state/rig';
import { useSetting } from '../state/settings';
import { SaveIcon } from '../components/icons';

export function SavePresetDialog({ title, vocabulary, onClose }: { title: string; vocabulary: TagVocabulary; onClose: () => void }) {
  const rig = useRig();
  const session = rig.rig!.session;
  const isUser = session.preset.id.startsWith('user/');
  const [lastAuthor, setLastAuthor] = useSetting('presets.author', '');
  const [info, setInfo] = useState<PresetInfo>(() => {
    const current = structuredClone(session.preset.info);
    if (!current.name) current.name = 'New Preset';
    // A copy of a factory preset is the user's own.
    if (!current.author || !isUser) current.author = lastAuthor;
    return current;
  });
  const [other, setOther] = useState(info.tags.other.join(', '));
  const [error, setError] = useState('');
  const [busy, setBusy] = useState(false);

  const save = async (overwrite: boolean) => {
    const name = info.name.trim();
    if (!name) {
      setError('Give the preset a name.');
      return;
    }
    const tags = {
      ...info.tags,
      other: other
        .split(',')
        .map((t) => t.trim())
        .filter(Boolean),
    };
    setBusy(true);
    const r = await rig.savePreset({ ...info, name, author: info.author.trim(), tags }, overwrite);
    setBusy(false);
    if (!r.ok) {
      setError(r.error ?? "The preset couldn't be saved.");
      return;
    }
    if (info.author.trim()) setLastAuthor(info.author.trim());
    onClose();
  };

  const onSubmit = (e: FormEvent) => {
    e.preventDefault();
    void save(isUser);
  };

  const toggle = (category: 'style' | 'character', tag: string) =>
    setInfo((i) => {
      const list = i.tags[category];
      return { ...i, tags: { ...i.tags, [category]: list.includes(tag) ? list.filter((t) => t !== tag) : [...list, tag] } };
    });

  // Tags already on the preset stay selectable even if they aren't in the
  // standard vocabulary.
  const options = (category: 'style' | 'character') => [...new Set([...vocabulary[category], ...info.tags[category]])];
  const instruments = [...new Set([...vocabulary.instrument, ...(info.tags.instrument ? [info.tags.instrument] : [])])];

  return (
    <Modal
      title={title}
      onClose={onClose}
      width={520}
      footer={
        <>
          {error && (
            <span className="mr-auto text-[#ff9c9c] text-[12px]" role="alert">
              {error}
            </span>
          )}
          <button type="button" className={btnClass} onClick={onClose}>
            Cancel
          </button>
          {isUser && (
            <button
              type="button"
              className={btnClass}
              disabled={busy}
              title="Keep the original and save this as a separate preset"
              onClick={() => void save(false)}
            >
              Save as New
            </button>
          )}
          <button type="submit" form="save-preset" className={`${btnClass} is-accent is-icon`} disabled={busy}>
            <SaveIcon />
            {isUser ? 'Save' : 'Save to User Presets'}
          </button>
        </>
      }
    >
      <form id="save-preset" className="flex flex-col gap-12" onSubmit={onSubmit}>
        <label className={formRowClass}>
          <span className={formLabelClass}>Name</span>
          <input
            className={fieldClass}
            value={info.name}
            maxLength={80}
            onChange={(e) => {
              setInfo({ ...info, name: e.target.value });
              setError('');
            }}
          />
        </label>
        <label className={formRowClass}>
          <span className={formLabelClass}>Author</span>
          <input className={fieldClass} value={info.author} maxLength={80} onChange={(e) => setInfo({ ...info, author: e.target.value })} />
        </label>
        <label className={formRowClass}>
          <span className={formLabelClass}>Description</span>
          <textarea
            className={`${fieldClass} is-area`}
            rows={2}
            value={info.description}
            maxLength={500}
            onChange={(e) => setInfo({ ...info, description: e.target.value })}
          />
        </label>
        <div className={formRowClass}>
          <span className={formLabelClass}>Instrument</span>
          <div className={`${segClass} is-inline`} role="radiogroup" aria-label="Instrument">
            {instruments.map((t) => (
              <button
                key={t}
                type="button"
                role="radio"
                aria-checked={info.tags.instrument === t}
                className={`${segBtnClass} ${info.tags.instrument === t ? 'is-on' : ''}`}
                onClick={() => setInfo({ ...info, tags: { ...info.tags, instrument: info.tags.instrument === t ? '' : t } })}
              >
                {t}
              </button>
            ))}
          </div>
        </div>
        {(['style', 'character'] as const).map((category) => (
          <div className={formRowClass} key={category}>
            <span className={formLabelClass}>{category === 'style' ? 'Style' : 'Character'}</span>
            <div className="flex flex-wrap gap-5 pt-2" role="group" aria-label={category}>
              {options(category).map((t) => (
                <button
                  key={t}
                  type="button"
                  aria-pressed={info.tags[category].includes(t)}
                  className={`py-3 px-10 rounded-[999px] [border:1px_solid_#000] [background:var(--well)] text-muted cursor-pointer text-[11.5px] font-semibold [box-shadow:var(--recess)] [transition:color_0.12s] hover:text-ink [&.is-on]:text-[#1c1503] [&.is-on]:[background:linear-gradient(#f7d27a,#dca52b)] [&.is-on]:border-[#6b4f10] [&.is-on]:[box-shadow:inset_0_1px_0_rgba(255,255,255,0.45),0_1px_2px_rgba(0,0,0,0.5)] ${info.tags[category].includes(t) ? 'is-on' : ''}`}
                  onClick={() => toggle(category, t)}
                >
                  {t}
                </button>
              ))}
            </div>
          </div>
        ))}
        <label className={formRowClass}>
          <span className={formLabelClass}>Other tags</span>
          <input className={fieldClass} value={other} placeholder="Comma separated, e.g. live, song: Opener" onChange={(e) => setOther(e.target.value)} />
        </label>
      </form>
    </Modal>
  );
}
