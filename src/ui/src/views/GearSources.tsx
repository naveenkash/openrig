// Which real product each model's circuit follows, and whose names those are.
import { btnClass } from '../ui/classes';
import { useState } from 'react';
import { Modal } from '../components/Modal';
import { matchesSearch, type Described } from '../gear/about';
import { useRig } from '../state/rig';

export function GearSources({ onClose }: { onClose: () => void }) {
  const { gear } = useRig();
  const [query, setQuery] = useState('');
  const room = gear.find((g) => Array.isArray(g.traits?.speakers))?.traits;
  const of = (category: string): Described[] => gear.filter((g) => g.category === category);
  const sections: [string, Described[]][] = [
    ['Amps', of('amp')],
    ['Cabinets', of('cab')],
    ['Speakers', (room?.speakers as Described[]) ?? []],
    ['Microphones', (room?.mics as Described[]) ?? []],
    ['Pedals', of('stomp')],
    ['Racks', of('rack')],
  ];
  return (
    <Modal
      title="Gear Sources & Trademarks"
      onClose={onClose}
      width={560}
      footer={
        <button type="button" className={`${btnClass} is-accent`} onClick={onClose}>
          Done
        </button>
      }
    >
      <div className="flex flex-col gap-12 text-[13px] leading-[1.5] text-muted">
        <p className="m-0">
          Product names below are trademarks of their respective owners, who are not associated with OpenRig and have not endorsed it. They are used only to say
          which product’s circuit or published data was studied. Gear that isn’t listed doesn’t follow a particular product.
        </p>
        <input
          type="search"
          className="w-full px-10 h-32 rounded-[6px] [border:1px_solid_#000] bg-[#0e0f12] text-ink"
          placeholder="Search by OpenRig’s name or the real one"
          aria-label="Search gear sources"
          value={query}
          onChange={(e) => setQuery(e.target.value)}
        />
        <div className="h-320 overflow-y-auto select-text">
          {sections.map(([title, all]) => {
            const shown = all.filter((g) => g.basedOn && matchesSearch(g, query));
            return shown.length === 0 ? null : (
              <section key={title} className="mb-14">
                <h3 className="m-0 mb-4 text-[13px] font-bold text-ink">{title}</h3>
                {shown.map((g) => (
                  <div key={g.name} className="flex gap-12 py-3 pr-10 [border-top:1px_solid_rgba(255,255,255,0.05)]">
                    <span className="flex-none w-170 text-ink">{g.name}</span>
                    <span>{g.basedOn}</span>
                  </div>
                ))}
              </section>
            );
          })}
        </div>
      </div>
    </Modal>
  );
}
