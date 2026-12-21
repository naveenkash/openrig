// Preferences (the reference app manual §9): settings that hold for every preset.
import { useState } from 'react';
import { Modal } from '../components/Modal';
import { useRig } from '../state/rig';
import { AudioSettings } from './AudioSettings';
import { useSetting } from '../state/settings';

export function Preferences({ onClose }: { onClose: () => void }) {
  const [tempoSource, setTempoSource] = useSetting<'global' | 'preset'>('tempoSource', 'global');
  const [cabLink, setCabLink] = useSetting('cabLink', true);
  const [cabBypass, setCabBypass] = useSetting('cabBypass', false);
  // A plugin's host owns the audio settings; the app has its own.
  const standalone = useRig().rig?.isStandalone ?? false;
  const [page, setPage] = useState<'general' | 'audio'>('general');
  return (
    <Modal
      title="Preferences"
      onClose={onClose}
      width={540}
      footer={
        <button type="button" className="btn btn--accent" onClick={onClose}>
          Done
        </button>
      }
    >
      {standalone && (
        <div className="seg prefs__pages" role="tablist" aria-label="Preferences page">
          {(['general', 'audio'] as const).map((p) => (
            <button key={p} type="button" role="tab" aria-selected={page === p} className={`seg__btn${page === p ? ' is-on' : ''}`} onClick={() => setPage(p)}>
              {p === 'general' ? 'General' : 'Audio & MIDI'}
            </button>
          ))}
        </div>
      )}
      {standalone && page === 'audio' && <AudioSettings />}
      <div className="prefs" hidden={standalone && page === 'audio'}>
        <section className="prefs__item">
          <div className="prefs__text">
            <h3>Tempo</h3>
            <p>
              {tempoSource === 'preset'
                ? 'Each preset sets its own tempo when it loads, and saves the tempo with it.'
                : 'One tempo for every preset: the host’s in a DAW, the BPM in the bottom bar otherwise.'}
            </p>
          </div>
          <div className="seg seg--inline" role="radiogroup" aria-label="Tempo source">
            {(['global', 'preset'] as const).map((s) => (
              <button
                key={s}
                type="button"
                role="radio"
                aria-checked={tempoSource === s}
                className={`seg__btn${tempoSource === s ? ' is-on' : ''}`}
                onClick={() => setTempoSource(s)}
              >
                {s === 'global' ? 'Global' : 'Preset'}
              </button>
            ))}
          </div>
        </section>
        <Switch
          title="Cab link"
          text="Changing the amp also loads the cabinet that goes with it. A loaded IR is left alone."
          on={cabLink}
          onChange={setCabLink}
        />
        <Switch
          title="Bypass all cabs"
          text="Turns the cabinet off in every preset, for playing through a real guitar cab. Presets aren’t changed."
          on={cabBypass}
          onChange={setCabBypass}
        />
      </div>
    </Modal>
  );
}

function Switch({ title, text, on, onChange }: { title: string; text: string; on: boolean; onChange: (on: boolean) => void }) {
  return (
    <section className="prefs__item">
      <div className="prefs__text">
        <h3>{title}</h3>
        <p>{text}</p>
      </div>
      <button type="button" role="switch" aria-checked={on} aria-label={title} className={`prefs__switch${on ? ' is-on' : ''}`} onClick={() => onChange(!on)}>
        <span />
      </button>
    </section>
  );
}
