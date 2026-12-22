// The Gear Selector's cab parts (the reference app's cab section lists speakers,
// mics and rooms beside the cabinets): speakers drag onto cones or fit the
// whole cab with a click, mics go on either stand, and a room is picked
// with a click.
import type { NodeInfo } from '../bridge/types';
import { RoomArt, SpeakerArt } from '../gear/CabArt';
import { speakerDrag } from '../gear/cabParts';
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
    return <div className="selector__empty">Add one of OpenRig’s cabinets to choose its speakers, mics and room. An IR Loader’s are part of its file.</div>;
  const value = (id: string) => cab.params.find((p) => p.id === id)?.value ?? 0;
  const set = (id: string, v: number) => rig.setParam(cab.id, id, v);
  const cones = Number(cab.status.cones ?? 1);
  const matches = (i: Info) => !query || `${i.name} ${i.description ?? ''}`.toLowerCase().includes(query.toLowerCase());
  const head = (text: string) => (
    <div className="cab-parts__for">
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
            <div key={s.name} className="selector__row">
              <button
                type="button"
                draggable
                className={`selector__item cab-part${fitted.includes(i) ? ' is-on' : ''}`}
                title={s.description}
                onDragStart={(e) => speakerDrag.start(e, i)}
                onDragEnd={speakerDrag.end}
                onClick={() => {
                  for (let c = 1; c <= cones; c++) set(`speaker${c}`, i);
                }}
              >
                <span className="cab-part__art cab-part__art--speaker">
                  <SpeakerArt index={i} />
                </span>
                <span className="selector__text">
                  <span className="selector__name">{s.name}</span>
                  <span className="selector__desc">{s.description}</span>
                </span>
                {fitted.includes(i) && (
                  <span className="cab-part__where">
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
        {head('Put a mic on stand 1 or 2 of')}
        {models.map((name, i) =>
          matches({ name }) ? (
            <div key={name} className="selector__row cab-part cab-part--mic">
              <span className="cab-part__art cab-part__art--mic">
                <MicThumb index={i} />
              </span>
              <span className="selector__name">{name}</span>
              {[1, 2].map((m) => {
                const on = Math.round(value(`mic${m}.model`)) === i;
                return (
                  <button
                    key={m}
                    type="button"
                    className={`cab-part__stand cab-part__stand--${m}${on ? ' is-on' : ''}`}
                    aria-pressed={on}
                    aria-label={`${name} on mic ${m}`}
                    title={`Use on mic ${m}`}
                    onClick={() => {
                      set(`mic${m}.model`, i);
                      if (value(`mic${m}.mute`) >= 0.5) set(`mic${m}.mute`, 0);
                    }}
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
  const roomOn = value('room.mute') < 0.5 && value('room.level') > -59.9;
  return (
    <>
      {head('Click to put the room mics in a room, for')}
      {rooms.map((r, i) =>
        matches(r) ? (
          <div key={r.name} className="selector__row">
            <button
              type="button"
              className={`selector__item cab-part${roomOn && current === i ? ' is-on' : ''}`}
              title={r.description}
              onClick={() => {
                set('room.type', i);
                if (value('room.mute') >= 0.5) set('room.mute', 0);
                if (value('room.level') <= -59.9) set('room.level', -12);
              }}
            >
              <span className="cab-part__art cab-part__art--room">
                <RoomArt index={i} />
              </span>
              <span className="selector__text">
                <span className="selector__name">{r.name}</span>
                <span className="selector__desc">{r.description}</span>
              </span>
              {roomOn && current === i && <span className="cab-part__where">On</span>}
            </button>
          </div>
        ) : null,
      )}
    </>
  );
}
