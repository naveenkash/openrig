// Preferences (the reference app manual §9): settings that hold for every preset.
import { btnClass, prefsItemClass, prefsSwitchClass, prefsTextClass, segBtnClass, segClass } from '../ui/classes';
import { useState } from 'react';
import { Modal } from '../components/Modal';
import { useRig } from '../state/rig';
import { AudioSettings } from './AudioSettings';
import { useSetting } from '../state/settings';
import { InputLevelSetting } from './InputLevelSetting';

export type PrefsPage = 'general' | 'audio';

export function Preferences({ onClose, initialPage = 'general' }: { onClose: () => void; initialPage?: PrefsPage }) {
  const [tempoSource, setTempoSource] = useSetting<'global' | 'preset'>('tempoSource', 'global');
  const [cabLink, setCabLink] = useSetting('cabLink', true);
  const [cabBypass, setCabBypass] = useSetting('cabBypass', false);
  // A plugin's host owns the audio settings; the app has its own.
  const standalone = useRig().rig?.isStandalone ?? false;
  const [page, setPage] = useState<PrefsPage>(initialPage);
  return (
    <Modal
      title="Preferences"
      onClose={onClose}
      width={540}
      footer={
        <button type="button" className={`${btnClass} is-accent`} onClick={onClose}>
          Done
        </button>
      }
    >
      {standalone && (
        <div className={`${segClass} mb-14`} role="tablist" aria-label="Preferences page">
          {(['general', 'audio'] as const).map((p) => (
            <button
              key={p}
              type="button"
              role="tab"
              aria-selected={page === p}
              className={`${segBtnClass} ${page === p ? 'is-on' : ''}`}
              onClick={() => setPage(p)}
            >
              {p === 'general' ? 'General' : 'Audio & MIDI'}
            </button>
          ))}
        </div>
      )}
      {standalone && page === 'audio' && <AudioSettings />}
      <div className="[&[hidden]]:hidden flex flex-col" hidden={standalone && page === 'audio'}>
        <section className={prefsItemClass}>
          <div className={prefsTextClass}>
            <h3>Tempo</h3>
            <p>
              {tempoSource === 'preset'
                ? 'Each preset sets its own tempo when it loads, and saves the tempo with it.'
                : 'One tempo for every preset: the host’s in a DAW, the BPM in the bottom bar otherwise.'}
            </p>
          </div>
          <div className={`${segClass} is-inline`} role="radiogroup" aria-label="Tempo source">
            {(['global', 'preset'] as const).map((s) => (
              <button
                key={s}
                type="button"
                role="radio"
                aria-checked={tempoSource === s}
                className={`${segBtnClass} ${tempoSource === s ? 'is-on' : ''}`}
                onClick={() => setTempoSource(s)}
              >
                {s === 'global' ? 'Global' : 'Preset'}
              </button>
            ))}
          </div>
        </section>
        <InputLevelSetting />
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
    <section className={prefsItemClass}>
      <div className={prefsTextClass}>
        <h3>{title}</h3>
        <p>{text}</p>
      </div>
      <button
        type="button"
        role="switch"
        aria-checked={on}
        aria-label={title}
        className={`${prefsSwitchClass} ${on ? 'is-on' : ''}`}
        onClick={() => onChange(!on)}
      >
        <span />
      </button>
    </section>
  );
}
