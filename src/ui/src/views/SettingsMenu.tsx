// The Top Bar's settings button (the reference app manual §3.1): a menu that
// goes straight to each settings page, and About.
import { btnClass, toolBtnClass } from '../ui/classes';
import { useRef, useState } from 'react';
import { ContextMenu, type MenuItem } from '../components/ContextMenu';
import { GearIcon } from '../components/icons';
import { Modal } from '../components/Modal';
import { useRig } from '../state/rig';
import { GearSources } from './GearSources';
import { MidiPanel, type MidiTab } from './MidiPanel';
import { Preferences, type PrefsPage } from './Preferences';

type Page = { kind: 'prefs'; page: PrefsPage } | { kind: 'midi'; tab: MidiTab } | { kind: 'sources' } | { kind: 'about' };

export function SettingsMenu({ standalone }: { standalone: boolean }) {
  const [menu, setMenu] = useState<{ x: number; y: number } | null>(null);
  const [page, setPage] = useState<Page | null>(null);
  const button = useRef<HTMLButtonElement>(null);
  const close = () => setPage(null);
  const items: MenuItem[] = [
    { label: 'Preferences…', action: () => setPage({ kind: 'prefs', page: 'general' }) },
    ...(standalone ? [{ label: 'Audio & MIDI Setup…', action: () => setPage({ kind: 'prefs', page: 'audio' }) }] : []),
    { label: 'MIDI Control…', action: () => setPage({ kind: 'midi', tab: 'global' }) },
    { label: 'Program Change…', action: () => setPage({ kind: 'midi', tab: 'programs' }) },
    ...(standalone ? [] : [{ label: 'Automation…', action: () => setPage({ kind: 'midi', tab: 'automation' }) }]),
    { label: 'Gear Sources & Trademarks…', action: () => setPage({ kind: 'sources' }) },
    { label: 'About OpenRig…', action: () => setPage({ kind: 'about' }) },
  ];
  return (
    <>
      <button
        ref={button}
        type="button"
        className={`${toolBtnClass} ${menu ? 'is-on' : ''}`}
        aria-label="Settings"
        aria-haspopup="menu"
        aria-expanded={!!menu}
        title="Settings: preferences, audio and MIDI devices, MIDI control, about"
        onClick={() => {
          const r = button.current!.getBoundingClientRect();
          setMenu({ x: r.right - 200, y: r.bottom + 6 });
        }}
      >
        <GearIcon />
      </button>
      {menu && <ContextMenu x={menu.x} y={menu.y} items={items} onClose={() => setMenu(null)} />}
      {page?.kind === 'prefs' && <Preferences initialPage={page.page} onClose={close} />}
      {page?.kind === 'midi' && <MidiPanel initialTab={page.tab} onClose={close} />}
      {page?.kind === 'sources' && <GearSources onClose={close} />}
      {page?.kind === 'about' && <About onClose={close} />}
    </>
  );
}

function About({ onClose }: { onClose: () => void }) {
  const version = useRig().rig?.version;
  return (
    <Modal
      title="About OpenRig"
      onClose={onClose}
      width={420}
      footer={
        <button type="button" className={`${btnClass} is-accent`} onClick={onClose}>
          Done
        </button>
      }
    >
      <div className="flex flex-col gap-10 text-[13px] leading-[1.5] text-muted [&_b]:text-ink [&_span]:select-text">
        <p className="m-0">
          <b>Version {version}</b>
          <br />
          An open-source amp and effects rig for guitar and bass.
        </p>
        <p className="m-0">
          Free to use, study, change and share under the AGPL-3.0 licence. It’s built with JUCE, React and other open-source projects, listed in
          THIRD_PARTY_NOTICES.md.
        </p>
        <p className="m-0">
          Real products are named only to say what a model is based on. Those names are trademarks of their respective owners, who are not associated with
          OpenRig and have not endorsed it.
        </p>
        <p className="m-0">
          Source, help and new versions:
          <br />
          <span className="text-ink">github.com/naveenkash/openrig</span>
        </p>
      </div>
    </Modal>
  );
}
