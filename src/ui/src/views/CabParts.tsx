// The Gear Selector's cab parts (the reference app's cab section lists speakers,
// mics and rooms beside the cabinets): speakers drag onto cones or fit the
// whole cab with a click, mics onto either
// stand, and a room onto the cab; each has a click that does the same.
import { cabPartArtClass, cabPartClass, cabPartWhereClass, selectorDescClass, selectorItemClass, selectorNameClass, selectorRowClass } from '../ui/classes';
import type { NodeInfo } from '../bridge/types';
import { RoomArt, SpeakerArt } from '../gear/CabArt';
import { fitMic, fitRoom, partDrag, roomIsOn } from '../gear/cabParts';
import { MicThumb } from '../gear/MicArt';
import { useRig } from '../state/rig';

export type CabPart = 'speakers' | 'mics' | 'rooms';
interface Info {
  name: string;
  description?: string;
}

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
  const value = (id: string) => cab.params.find((p) => p.id === id)?.value ?? 0;
  const set = (id: string, v: number) => rig.setParam(cab.id, id, v);
  const cones = Number(cab.status.cones ?? 1);
  const matches = (i: Info) => !query || `${i.name} ${i.description ?? ''}`.toLowerCase().includes(query.toLowerCase());
  const head = (text: string) => (
    <div className="mx-12 mt-8 mb-6 text-[11px] leading-[1.4] text-muted [&_strong]:text-ink [&_strong]:font-semibold">
      {text} <strong>{cab.name}</strong>
    </div>
  );

  if (part === 'speakers') {
    const speakers = (cab.status.speakers as Info[]) ?? [];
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
                title={s.description}
                onDragStart={(e) => partDrag.start(e, 'speaker', i)}
                onDragEnd={partDrag.end}
                onClick={() => {
                  for (let c = 1; c <= cones; c++) set(`speaker${c}`, i);
                }}
              >
                <span className={`${cabPartArtClass} is-speaker`}>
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
    const models = cab.params.find((p) => p.id === 'mic1.model')?.choices ?? [];
    return (
      <>
        {head('Drag onto a mic, or pick stand 1 or 2 of')}
        {models.map((name, i) =>
          matches({ name }) ? (
            <div
              key={name}
              className={`${selectorRowClass} ${cabPartClass} is-mic cursor-grab active:cursor-grabbing`}
              draggable
              title={`${name}: drag onto either mic, or pick its stand`}
              onDragStart={(e) => partDrag.start(e, 'mic', i)}
              onDragEnd={partDrag.end}
            >
              <span className={`${cabPartArtClass} is-mic`}>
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
          ) : null,
        )}
      </>
    );
  }

  const rooms = (cab.status.rooms as Info[]) ?? [];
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
              <span className={`${cabPartArtClass} is-room`}>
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
