// The Gear Selector's cab parts (the reference app's cab section lists speakers,
// mics and rooms beside the cabinets): speakers drag onto cones or fit the
// whole cab with a click, mics onto either
// stand, and a room onto the cab; each has a click that does the same.
import { aboutGear, matchesSearch, type Described } from '../gear/about';
import { cabPartArtClass, cabPartClass, cabPartWhereClass, selectorDescClass, selectorItemClass, selectorNameClass, selectorRowClass } from '../ui/classes';
import type { NodeInfo } from '../bridge/types';
import { RoomArt, SpeakerArt } from '../gear/CabArt';
import { fitMic, fitRoom, partDrag, roomIsOn, valueOf } from '../gear/cabParts';
import { MicThumb } from '../gear/MicArt';
import { useRig } from '../state/rig';

export type CabPart = 'speakers' | 'mics' | 'rooms';
// The cab the parts go to: the selected one, or the rig's first cab room.
function useTargetCab(): NodeInfo | undefined {
  const rig = useRig();
  const isRoom = (n?: NodeInfo) => !!n && Array.isArray(n.status.speakers);
  const selected = rig.selection.kind === 'node' ? rig.node(rig.selection.id) : undefined;
  if (isRoom(selected)) return selected;
  for (const z of rig.rig?.zones ?? []) {
    if (z.role !== 'cab') continue;
    const found = z.nodes.map((id) => rig.node(id)).find(isRoom);
    if (found) return found;
  }
  return undefined;
}

export function CabParts({ part, query }: { part: CabPart; query: string }) {
  const rig = useRig();
  const cab = useTargetCab();
  if (!cab)
    return (
      <div className="text-muted p-18 text-center text-pretty">
        Add one of OpenRig’s cabinets to choose its speakers, mics and room. An IR Loader’s are part of its file.
      </div>
    );
  const value = (id: string) => valueOf(cab, id);
  const set = (id: string, v: number) => rig.setParam(cab.id, id, v);
  const cones = Number(cab.status.cones ?? 1);
  const matches = (i: Described) => matchesSearch(i, query);
  const head = (text: string) => (
    <div className="mx-12 mt-8 mb-6 text-[11px] leading-[1.4] text-muted [&_strong]:text-ink [&_strong]:font-semibold">
      {text} <strong>{cab.name}</strong>
    </div>
  );

  if (part === 'speakers') {
    const speakers = (cab.status.speakers as Described[]) ?? [];
    const fitted = Array.from({ length: cones }, (_, i) => Math.round(value(`speaker${i + 1}`)));
    return (
      <>
        {head(cones > 1 ? 'Drag onto a cone, or click to fit every cone of' : 'Click to fit')}
        {speakers.map((s, i) =>
          matches(s) ? (
            <div key={s.name} className={selectorRowClass}>
              <button
                type="button"
                draggable
                className={`${selectorItemClass} ${cabPartClass} ${fitted.includes(i) ? 'is-on' : ''}`}
                title={aboutGear(s)}
                onDragStart={(e) => partDrag.start(e, 'speaker', i)}
                onDragEnd={partDrag.end}
                onClick={() => {
                  for (let c = 1; c <= cones; c++) set(`speaker${c}`, i);
                }}
              >
                <span className={`${cabPartArtClass} is-speaker`} data-drag-picture>
                  <SpeakerArt index={i} />
                </span>
                <span className="flex flex-col min-w-0 gap-1">
                  <span className={selectorNameClass}>{s.name}</span>
                  <span className={selectorDescClass}>{s.description}</span>
                </span>
                {fitted.includes(i) && (
                  <span className={cabPartWhereClass}>
                    {cones > 1 && fitted.every((f) => f === i) ? 'All' : fitted.flatMap((f, c) => (f === i ? [c + 1] : [])).join(' · ')}
                  </span>
                )}
              </button>
            </div>
          ) : null,
        )}
      </>
    );
  }

  if (part === 'mics') {
    const models = (cab.status.mics as Described[]) ?? [];
    return (
      <>
        {head('Drag onto a mic, or pick stand 1 or 2 of')}
        {models.map((mic, i) => {
          const { name } = mic;
          return matches(mic) ? (
            <div
              key={name}
              className={`${selectorRowClass} ${cabPartClass} is-mic cursor-grab active:cursor-grabbing`}
              draggable
              title={`${aboutGear(mic)} Drag onto either mic, or pick its stand.`}
              onDragStart={(e) => partDrag.start(e, 'mic', i)}
              onDragEnd={partDrag.end}
            >
              <span className={`${cabPartArtClass} is-mic`} data-drag-picture>
                <MicThumb index={i} />
              </span>
              <span className={selectorNameClass}>{name}</span>
              {[1, 2].map((m) => {
                const on = Math.round(value(`mic${m}.model`)) === i;
                return (
                  <button
                    key={m}
                    type="button"
                    className={`size-24 flex-none [border:1px_solid_#000] rounded-[50%] cursor-pointer text-[11px] font-bold text-muted [background:linear-gradient(#34373e,#24262b)] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.08)] hover:text-ink [&.is-1.is-on]:text-[#1c1505] [&.is-1.is-on]:[background:linear-gradient(#f7d27a,#d9a531)] [&.is-2.is-on]:text-[#04202a] [&.is-2.is-on]:[background:linear-gradient(#7fdcf5,#33b0d4)] is-${m} ${on ? 'is-on' : ''}`}
                    aria-pressed={on}
                    aria-label={`${name} on mic ${m}`}
                    title={`Use on mic ${m}`}
                    onClick={() => fitMic(cab, m, i, set)}
                  >
                    {m}
                  </button>
                );
              })}
            </div>
          ) : null;
        })}
      </>
    );
  }

  const rooms = (cab.status.rooms as Described[]) ?? [];
  const current = Math.round(value('room.type'));
  const roomOn = roomIsOn(cab);
  return (
    <>
      {head('Drag onto the cab, or click, to change the room of')}
      {rooms.map((r, i) =>
        matches(r) ? (
          <div key={r.name} className={selectorRowClass}>
            <button
              type="button"
              className={`${selectorItemClass} ${cabPartClass} ${roomOn && current === i ? 'is-on' : ''}`}
              title={r.description}
              draggable
              onDragStart={(e) => partDrag.start(e, 'room', i)}
              onDragEnd={partDrag.end}
              onClick={() => fitRoom(cab, i, set)}
            >
              <span className={`${cabPartArtClass} is-room`} data-drag-picture>
                <RoomArt index={i} />
              </span>
              <span className="flex flex-col min-w-0 gap-1">
                <span className={selectorNameClass}>{r.name}</span>
                <span className={selectorDescClass}>{r.description}</span>
              </span>
              {roomOn && current === i && <span className={cabPartWhereClass}>On</span>}
            </button>
          </div>
        ) : null,
      )}
    </>
  );
}
