// The cab room (F8, F8a, F8b): a built-in cabinet with two close mics you
// drag over its cones, an overhead pair for the room, and a console with
// pages for the mics, the speakers in each cone, the room and the cab's
// tone. Cones glow with how much they bleed into the focused mic.
import { btnClass } from '../ui/classes';
import { useState } from 'react';
import type { NodeInfo, ParamInfo } from '../bridge/types';
import { ToggleSwitch } from '../components/Controls';
import { Knob } from '../components/Knob';
import { useRig } from '../state/rig';
import { speakerDrag } from './cabParts';
import { RoomArt, SpeakerArt } from './CabArt';
import { Dropdown } from '../components/Dropdown';
import { CabFront, type Info } from './CabFront';

type Page = 'mics' | 'speakers' | 'room' | 'cab';

const pages: { id: Page; label: string }[] = [
  { id: 'mics', label: 'Mics' },
  { id: 'speakers', label: 'Speakers' },
  { id: 'room', label: 'Room' },
  { id: 'cab', label: 'Cab' },
];

const cabParams = ['lowCut', 'highCut', 'tilt', 'size', 'volume', 'delay'];

export function CabRoom({ node }: { node: NodeInfo }) {
  const rig = useRig();
  const [page, setPage] = useState<Page>('mics');
  const [focus, setFocus] = useState(0);
  const p = (id: string) => node.params.find((x) => x.id === id);
  const v = (id: string, fallback = 0) => p(id)?.value ?? fallback;
  const set = (id: string) => (value: number) => rig.setParam(node.id, id, value);
  const rooms = (node.status.rooms as Info[] | undefined) ?? [];
  const cones = Number(node.status.cones ?? 4);
  const roomOn = v('room.mute', 1) < 0.5 && v('room.level') > -59.9;

  return (
    <div className="cab-scene cab-scene--room" data-room={roomOn ? Math.round(v('room.type')) : undefined}>
      <CabFront node={node} focus={focus} onFocus={setFocus} roomOn={roomOn} roomName={rooms[Math.round(v('room.type'))]?.name ?? ''} />
      <div className="cab-panel cab-console">
        <div className="cab-console__tabs" role="tablist" aria-label="Cab room">
          {pages.map((t) => (
            <button
              key={t.id}
              type="button"
              role="tab"
              aria-selected={page === t.id}
              className={`cab-console__tab${page === t.id ? ' is-on' : ''}`}
              onClick={() => setPage(t.id)}
            >
              {t.label}
            </button>
          ))}
        </div>
        <div className="cab-console__page" role="tabpanel">
          {page === 'mics' && (
            <div className="cab-mics">
              {[0, 1].map((m) => (
                <MicChannel key={m} node={node} index={m} focused={focus === m} onFocus={() => setFocus(m)} cones={cones} />
              ))}
            </div>
          )}
          {page === 'speakers' && <SpeakerPage node={node} cones={cones} />}
          {page === 'room' && (
            <div className="cab-roompage">
              <div className="cab-roompage__head">
                <ToggleSwitch
                  param={{ ...(p('room.mute') as ParamInfo), value: roomOn ? 1 : 0, name: 'Room' }}
                  onChange={(on) => {
                    set('room.mute')(on ? 0 : 1);
                    if (on && v('room.level') <= -59.9) set('room.level')(-12);
                  }}
                  label="Room mics"
                />
              </div>
              <div className="cab-rooms" role="radiogroup" aria-label="Room">
                {rooms.map((r, i) => (
                  <button
                    key={r.name}
                    type="button"
                    role="radio"
                    aria-checked={Math.round(v('room.type')) === i}
                    className={`cab-tile cab-tile--room${Math.round(v('room.type')) === i ? ' is-on' : ''}`}
                    title={r.description}
                    onClick={() => {
                      // Choosing a room is asking to hear it: the room mics come on with it.
                      set('room.type')(i);
                      if (v('room.mute', 1) >= 0.5) set('room.mute')(0);
                      if (v('room.level') <= -59.9) set('room.level')(-12);
                    }}
                  >
                    <RoomArt index={i} />
                    <span className="cab-tile__name">{r.name}</span>
                  </button>
                ))}
              </div>
              <div className="cab-roompage__about">{rooms[Math.round(v('room.type'))]?.description}</div>
              <div className={`cab-console__knobs${roomOn ? '' : ' is-off'}`}>
                {['room.level', 'room.width', 'room.predelay'].map((id) => {
                  const param = p(id);
                  return param ? <Knob key={id} param={param} onChange={set(id)} look="rack" size={44} label={param.name.replace('Room ', '')} /> : null;
                })}
              </div>
            </div>
          )}
          {page === 'cab' && (
            <div className="cab-tone">
              <div className="cab-console__knobs cab-console__knobs--grid">
                {cabParams.map((id) => {
                  const param = p(id);
                  return param ? <Knob key={id} param={param} onChange={set(id)} look="rack" size={40} /> : null;
                })}
              </div>
              <div className="cab-console__switches">
                {['on', 'polarity'].map((id) => {
                  const param = p(id);
                  return param ? <ToggleSwitch key={id} param={param} onChange={set(id)} /> : null;
                })}
              </div>
            </div>
          )}
        </div>
      </div>
    </div>
  );
}

// Every speaker as a tile, and which one is in each cone.
function SpeakerPage({ node, cones }: { node: NodeInfo; cones: number }) {
  const rig = useRig();
  const p = (id: string) => node.params.find((x) => x.id === id);
  const v = (id: string) => p(id)?.value ?? 0;
  const set = (id: string) => (value: number) => rig.setParam(node.id, id, value);
  const speakers = (node.status.speakers as Info[] | undefined) ?? [];
  return (
    <div className="cab-speakers">
      <div
        className="grid max-h-232 grid-cols-[repeat(4,minmax(0,1fr))] gap-6 overflow-y-auto pb-10 [border-bottom:1px_solid_rgba(255,255,255,0.07)]"
        aria-label="Speakers"
      >
        {speakers.map((sp, i) => (
          <button
            key={sp.name}
            type="button"
            className={`cab-tile cab-tile--speaker${Array.from({ length: cones }, (_, c) => Math.round(v(`speaker${c + 1}`))).every((x) => x === i) ? ' is-on' : ''}`}
            draggable={cones > 1}
            title={`${sp.description ?? sp.name}. Click to fit it in ${cones > 1 ? 'every cone, or drag it onto one' : 'the cab'}.`}
            onDragStart={(e) => speakerDrag.start(e, i)}
            onDragEnd={speakerDrag.end}
            onClick={() => {
              for (let c = 1; c <= cones; c++) set(`speaker${c}`)(i);
            }}
          >
            <SpeakerArt index={i} />
            <span className="cab-tile__name">{sp.name}</span>
          </button>
        ))}
      </div>
      <div className={`grid gap-10 ${cones > 2 ? 'grid-cols-2' : ''}`}>
        {Array.from({ length: cones }, (_, i) => {
          const param = p(`speaker${i + 1}`);
          if (!param) return null;
          const chosen = speakers[Math.round(param.value)];
          return (
            <div key={i} className="cab-speakers__row" title={chosen?.description}>
              <span className="cab-speakers__cone">{cones > 1 ? i + 1 : '•'}</span>
              <div className="cab-speakers__pick">
                <Select param={param} label={`Speaker in cone ${i + 1}`} onChange={set(param.id)} />
                {cones <= 2 && <span className="cab-speakers__about">{chosen?.description}</span>}
              </div>
            </div>
          );
        })}
      </div>
      {cones > 1 && (
        <button
          type="button"
          className={`${btnClass} is-small cab-speakers__all`}
          onClick={() => {
            for (let i = 2; i <= cones; i++) set(`speaker${i}`)(v('speaker1'));
          }}
        >
          Fit cone 1's speaker in every cone
        </button>
      )}
    </div>
  );
}

function MicChannel({ node, index, focused, onFocus, cones }: { node: NodeInfo; index: number; focused: boolean; onFocus: () => void; cones: number }) {
  const rig = useRig();
  const k = `mic${index + 1}.`;
  const p = (id: string) => node.params.find((x) => x.id === k + id);
  const set = (id: string) => (value: number) => rig.setParam(node.id, k + id, value);
  const model = p('model');
  const cone = p('cone');
  const mute = p('mute');
  const on = (mute?.value ?? 0) < 0.5;
  return (
    <div className={`mic-channel mic-channel--${index ? 'second' : 'first'}${focused ? ' is-focused' : ''}${on ? '' : ' is-off'}`} onPointerDown={onFocus}>
      <div className="mic-channel__head">
        <span className="mic-channel__badge">{index + 1}</span>
        <span className="mic-channel__title">Mic {index + 1}</span>
        {mute && (
          <button
            type="button"
            className={`mic-channel__power${on ? ' is-on' : ''}`}
            aria-pressed={on}
            aria-label={`Mic ${index + 1} ${on ? 'on' : 'off'}`}
            title={on ? 'This mic is on. Click to mute it' : 'This mic is muted. Click to switch it on'}
            onClick={() => set('mute')(on ? 1 : 0)}
          >
            <span className="mic-channel__led" />
            {on ? 'On' : 'Off'}
          </button>
        )}
      </div>
      {model && <Select param={model} label={`Mic ${index + 1} model`} onChange={set('model')} />}
      {cone && cones > 1 && (
        <div className="mic-channel__cones" role="radiogroup" aria-label={`Mic ${index + 1} cone`}>
          {Array.from({ length: cones }, (_, i) => (
            <button
              key={i}
              type="button"
              role="radio"
              aria-checked={Math.round(cone.value) === i}
              className={`mic-channel__cone${Math.round(cone.value) === i ? ' is-on' : ''}`}
              onClick={() => set('cone')(i)}
              title={`Aim at cone ${i + 1}`}
            >
              {i + 1}
            </button>
          ))}
        </div>
      )}
      <div className="mic-channel__knobs group/micChannelKnobs [&.is-four]:grid-cols-[repeat(4,minmax(0,1fr))] [&_.is-idle]:opacity-40 is-four">
        {(['distance', 'level', 'pan'] as const).map((id) => {
          const param = p(id);
          const knob = param ? (
            <Knob key={id} param={param} onChange={set(id)} look="rack" size={30} label={id === 'distance' ? 'Distance' : id === 'level' ? 'Level' : 'Pan'} />
          ) : null;
          return id === 'level' ? [<RotateWheel key="rotate" x={p('x')} y={p('y')} set={set} />, knob] : knob;
        })}
      </div>
      <div className="mic-channel__switches">
        {(['angle', 'invert'] as const).map((id) => {
          const param = p(id);
          return param ? <ToggleSwitch key={id} param={param} onChange={set(id)} label={id === 'angle' ? '45°' : 'Invert'} /> : null;
        })}
      </div>
    </div>
  );
}

// The reference app's rotation wheel: carries the mic around the cone's centre at
// the distance from it that it already has.
function RotateWheel({ x, y, set }: { x?: ParamInfo; y?: ParamInfo; set: (id: string) => (v: number) => void }) {
  if (!x || !y) return null;
  const radius = Math.min(10, Math.hypot(x.value, y.value));
  // Clockwise from the top of the cone, 0 to 360.
  const angle = radius < 0.05 ? 0 : ((Math.atan2(x.value, y.value) * 180) / Math.PI + 360) % 360;
  const param: ParamInfo = { id: 'rotate', name: 'Rotate', min: 0, max: 360, default: 0, value: angle, unit: '°', kind: 'continuous', skew: 0 };
  return (
    <div
      className={radius < 0.05 ? 'is-idle' : undefined}
      title={radius < 0.05 ? 'The mic is on the cone’s centre: move it off-centre to rotate it' : 'Move the mic around the cone’s centre'}
    >
      <Knob
        param={param}
        look="rack"
        size={30}
        label="Rotate"
        onChange={(degrees) => {
          if (radius < 0.05) return;
          const a = (degrees * Math.PI) / 180;
          const round = (n: number) => Math.round(n * 100) / 100;
          set('x')(round(radius * Math.sin(a)));
          set('y')(round(radius * Math.cos(a)));
        }}
      />
    </div>
  );
}

function Select({ param, label, onChange }: { param: ParamInfo; label: string; onChange: (v: number) => void }) {
  return (
    <label className="cab-select cabSelect">
      <Dropdown aria-label={label} value={Math.round(param.value)} onChange={(e) => onChange(Number(e.target.value))}>
        {(param.choices ?? []).map((c, i) => (
          <option key={c} value={i}>
            {c}
          </option>
        ))}
      </Dropdown>
    </label>
  );
}
