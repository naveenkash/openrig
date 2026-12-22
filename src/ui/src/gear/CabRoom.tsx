// The cab room (F8, F8a, F8b): a built-in cabinet with two close mics you
// drag over its cones, an overhead pair for the room, and a console with
// pages for the mics, the speakers in each cone, the room and the cab's
// tone. Cones glow with how much they bleed into the focused mic.
import { btnClass } from '../ui/classes';
import { useLayoutEffect, useRef, useState, type DragEvent, type PointerEvent } from 'react';
import type { NodeInfo, ParamInfo } from '../bridge/types';
import { ToggleSwitch } from '../components/Controls';
import { Knob } from '../components/Knob';
import { useRig } from '../state/rig';
import { CabBox } from './Faceplates';
import { coneGains, geometryOf } from './cabGeometry';
import { SPEAKER_MIME, speakerDrag } from './cabParts';
import { RoomArt, SpeakerArt } from './CabArt';
import { MicArt, micLooks, OverheadArt, StandArt } from './MicArt';
import { Dropdown } from '../components/Dropdown';

// How far to each side of the cab the stands' scene reaches, and how far below the cab's front the floor is.
const STAND_REACH = 190;
const FLOOR_DROP = 30;

type Page = 'mics' | 'speakers' | 'room' | 'cab';
const pages: { id: Page; label: string }[] = [
  { id: 'mics', label: 'Mics' },
  { id: 'speakers', label: 'Speakers' },
  { id: 'room', label: 'Room' },
  { id: 'cab', label: 'Cab' },
];
// The look of each mic model, by index (src/dsp/CabSynth.h, Mic).
const cabParams = ['lowCut', 'highCut', 'tilt', 'size', 'volume', 'delay'];

interface Info {
  name: string;
  description: string;
}

// A cone as drawn: its centre and the reach of a mic offset of 1, in the
// cab front's own pixels.
interface ConeSpot {
  x: number;
  y: number;
  r: number;
}

export function CabRoom({ node }: { node: NodeInfo }) {
  const rig = useRig();
  const [page, setPage] = useState<Page>('mics');
  const [focus, setFocus] = useState(0);
  const p = (id: string) => node.params.find((x) => x.id === id);
  const v = (id: string, fallback = 0) => p(id)?.value ?? fallback;
  const set = (id: string) => (value: number) => rig.setParam(node.id, id, value);
  const speakers = (node.status.speakers as Info[] | undefined) ?? [];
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
          {page === 'speakers' && (
            <div className="cab-speakers">
              <div className="grid grid-cols-[repeat(4,minmax(0,1fr))] gap-6 pb-10 [border-bottom:1px_solid_rgba(255,255,255,0.07)]" aria-label="Speakers">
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
              {Array.from({ length: cones }, (_, i) => {
                const param = p(`speaker${i + 1}`);
                if (!param) return null;
                const chosen = speakers[Math.round(param.value)];
                return (
                  <div key={i} className="cab-speakers__row">
                    <span className="cab-speakers__cone">{cones > 1 ? i + 1 : '•'}</span>
                    <div className="cab-speakers__pick">
                      <Select param={param} label={`Speaker in cone ${i + 1}`} onChange={set(param.id)} />
                      <span className="cab-speakers__about">{chosen?.description}</span>
                    </div>
                  </div>
                );
              })}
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
          )}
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

// The cabinet with its mics. Mics are dragged by their heads; dropping one
// over another cone moves it there.
function CabFront({
  node,
  focus,
  onFocus,
  roomOn,
  roomName,
}: {
  node: NodeInfo;
  focus: number;
  onFocus: (m: number) => void;
  roomOn: boolean;
  roomName: string;
}) {
  const rig = useRig();
  const wrap = useRef<HTMLDivElement>(null);
  const [spots, setSpots] = useState<ConeSpot[]>([]);
  const [front, setFront] = useState({ w: 0, h: 0 });
  const drag = useRef<number | null>(null);
  const [dropCone, setDropCone] = useState<number | null>(null);
  const geometry = geometryOf(node.status);
  const v = (id: string, fallback = 0) => node.params.find((x) => x.id === id)?.value ?? fallback;

  // Where the cones are drawn, measured once laid out.
  useLayoutEffect(() => {
    const el = wrap.current;
    if (!el) return;
    const measure = () => {
      const next = [...el.querySelectorAll<HTMLElement>('.cab-box__cone')].map((c) => ({
        x: c.offsetLeft + c.offsetWidth / 2,
        y: c.offsetTop + c.offsetHeight / 2,
        r: c.offsetWidth * 0.36,
      }));
      setSpots((prev) => (JSON.stringify(prev) === JSON.stringify(next) ? prev : next));
      const box = el.querySelector<HTMLElement>('.cab-box__front');
      if (box) setFront((prev) => (prev.w === box.offsetWidth && prev.h === box.offsetHeight ? prev : { w: box.offsetWidth, h: box.offsetHeight }));
    };
    const ro = new ResizeObserver(measure);
    ro.observe(el);
    measure();
    return () => ro.disconnect();
  }, [node.type]);

  const mic = (m: number) => {
    const k = `mic${m + 1}.`;
    return {
      model: Math.round(v(`${k}model`)),
      cone: Math.min(Math.round(v(`${k}cone`)), Math.max(0, spots.length - 1)),
      x: v(`${k}x`) / 10,
      y: v(`${k}y`) / 10,
      distance: v(`${k}distance`) / 10,
      muted: v(`${k}mute`) >= 0.5 || v(`${k}level`) <= -59.9,
    };
  };
  // Where mic m and its stand are drawn, in the cab front's own pixels. Mic 1's
  // stand is on the floor to the left of the cab, mic 2's to the right; the
  // boom runs from the stand's clamp to the mic, which lies along it.
  const placed = (m: number) => {
    const at = mic(m);
    const s = spots[at.cone] ?? spots[0]!;
    const mx = s.x + at.x * s.r;
    const my = s.y - at.y * s.r;
    const px = m === 0 ? -STAND_REACH * 0.62 : front.w + STAND_REACH * 0.62;
    const py = front.h * (m === 0 ? 0.36 : 0.44);
    return {
      ...at,
      mx,
      my,
      px,
      py,
      reach: Math.hypot(px - mx, py - my),
      // MicArt points up the page; turned by this, its boom runs to the clamp.
      turn: (Math.atan2(-(px - mx), py - my) * 180) / Math.PI,
      scale: 1 - 0.35 * at.distance,
      drop: front.h + FLOOR_DROP - py,
    };
  };
  const focused = mic(focus);
  const gains = geometry && !focused.muted ? coneGains(geometry, focused.cone, focused.x, focused.y, focused.distance) : [];

  const move = (e: PointerEvent<HTMLElement>, m: number) => {
    const front = wrap.current?.querySelector<HTMLElement>('.cab-box__front');
    if (!front || !spots.length) return;
    const rect = front.getBoundingClientRect();
    const scale = rect.width / front.offsetWidth; // the stage is scaled
    const px = (e.clientX - rect.left) / scale;
    const py = (e.clientY - rect.top) / scale;
    let cone = 0;
    spots.forEach((s, i) => {
      if (Math.hypot(px - s.x, py - s.y) < Math.hypot(px - spots[cone]!.x, py - spots[cone]!.y)) cone = i;
    });
    const s = spots[cone]!;
    let x = (px - s.x) / s.r;
    let y = -(py - s.y) / s.r;
    const len = Math.hypot(x, y);
    if (len > 1) {
      x /= len;
      y /= len;
    }
    const k = `mic${m + 1}.`;
    const round = (n: number) => Math.round(n * 1000) / 100; // 0.01 knob steps
    if (cone !== Math.round(v(`${k}cone`))) rig.setParam(node.id, `${k}cone`, cone);
    if (round(x) !== v(`${k}x`)) rig.setParam(node.id, `${k}x`, round(x));
    if (round(y) !== v(`${k}y`)) rig.setParam(node.id, `${k}y`, round(y));
  };

  // A speaker dragged over the cab: the cone under the pointer takes it.
  const coneAt = (e: DragEvent<HTMLElement>) => {
    const front = wrap.current?.querySelector<HTMLElement>('.cab-box__front');
    if (!front || !spots.length) return null;
    const rect = front.getBoundingClientRect();
    const scale = rect.width / front.offsetWidth;
    const px = (e.clientX - rect.left) / scale;
    const py = (e.clientY - rect.top) / scale;
    let cone = 0;
    spots.forEach((s, i) => {
      if (Math.hypot(px - s.x, py - s.y) < Math.hypot(px - spots[cone]!.x, py - spots[cone]!.y)) cone = i;
    });
    return cone;
  };

  return (
    <div
      className="cab-scene__cab cab-room__cab"
      ref={wrap}
      onDragOver={(e) => {
        if (!speakerDrag.isOver(e)) return;
        e.preventDefault();
        e.dataTransfer.dropEffect = 'copy';
        setDropCone(coneAt(e));
      }}
      onDragLeave={() => setDropCone(null)}
      onDrop={(e) => {
        const cone = coneAt(e);
        const speaker = Number(e.dataTransfer.getData(SPEAKER_MIME));
        setDropCone(null);
        if (cone === null || !Number.isFinite(speaker)) return;
        e.preventDefault();
        rig.setParam(node.id, `speaker${cone + 1}`, speaker);
      }}
    >
      <div className={`overheads${roomOn ? ' is-on' : ''}`} title={roomOn ? `Room mics: ${roomName}` : 'Room mics (off)'}>
        <OverheadArt />
        <span className="overheads__label">{roomOn ? roomName : 'Room off'}</span>
      </div>
      <CabBox node={node}>
        <div className="cab-room__layer">
          {spots.map((s, i) => (
            <span
              key={i}
              className="cab-room__bleed"
              style={{ left: s.x, top: s.y, width: s.r * 2.6, height: s.r * 2.6, opacity: Math.min(1, (gains[i] ?? 0) * (i === focused.cone ? 0.55 : 1.4)) }}
            />
          ))}
          {dropCone !== null && spots[dropCone] && (
            <span
              className="absolute [transform:translate(-50%,-50%)] rounded-[50%] pointer-events-none [box-shadow:0_0_0_3px_rgba(255,255,255,0.9),0_0_26px_rgba(255,255,255,0.55),inset_0_0_30px_rgba(255,255,255,0.18)]"
              style={{ left: spots[dropCone].x, top: spots[dropCone].y, width: spots[dropCone].r * 2.9, height: spots[dropCone].r * 2.9 }}
            />
          )}
          {spots.length > 0 && front.w > 0 && (
            <>
              {/* Both mics on their floor stands, as one drawing over the cab and the floor beside it. */}
              <svg
                className="mic-scene"
                width={front.w + 2 * STAND_REACH}
                height={front.h + STAND_REACH}
                viewBox={`${-STAND_REACH} ${-40} ${front.w + 2 * STAND_REACH} ${front.h + STAND_REACH}`}
                aria-hidden="true"
              >
                <defs>
                  {/* A mic that is off stands there unlit. */}
                  <filter id="mic-off" x="-20%" y="-20%" width="140%" height="140%" colorInterpolationFilters="sRGB">
                    <feColorMatrix type="saturate" values="0.15" />
                    <feComponentTransfer>
                      <feFuncR type="linear" slope="0.42" />
                      <feFuncG type="linear" slope="0.42" />
                      <feFuncB type="linear" slope="0.42" />
                    </feComponentTransfer>
                  </filter>
                </defs>
                {[0, 1].map((m) => {
                  const g = placed(m);
                  return (
                    <g key={m} filter={g.muted ? 'url(#mic-off)' : undefined}>
                      <g transform={`translate(${g.px} ${g.py})`}>
                        <StandArt drop={g.drop} turn={g.turn} />
                      </g>
                      <g transform={`translate(${g.mx} ${g.my}) rotate(${g.turn}) scale(${g.scale})`}>
                        <MicArt look={micLooks[g.model] ?? 'dynamic'} boom={g.reach / g.scale} />
                      </g>
                    </g>
                  );
                })}
              </svg>
              {[0, 1].map((m) => {
                const g = placed(m);
                return (
                  <span
                    key={m}
                    className="mic__handle"
                    style={{ left: g.mx, top: g.my, transform: `rotate(${g.turn}deg) scale(${g.scale})` }}
                    role="slider"
                    tabIndex={0}
                    aria-label={`Mic ${m + 1} position`}
                    aria-valuetext={`cone ${g.cone + 1}, offset ${(g.x * 10).toFixed(1)}, height ${(g.y * 10).toFixed(1)}`}
                    title={`Mic ${m + 1}: drag to move`}
                    onPointerDown={(e) => {
                      e.currentTarget.setPointerCapture(e.pointerId);
                      drag.current = m;
                      onFocus(m);
                    }}
                    onPointerMove={(e) => drag.current === m && move(e, m)}
                    onPointerUp={() => (drag.current = null)}
                    onPointerCancel={() => (drag.current = null)}
                    onKeyDown={(e) => {
                      const k = `mic${m + 1}.`;
                      const step = e.shiftKey ? 0.1 : 0.5;
                      const dx = e.key === 'ArrowRight' ? step : e.key === 'ArrowLeft' ? -step : 0;
                      const dy = e.key === 'ArrowUp' ? step : e.key === 'ArrowDown' ? -step : 0;
                      if (!dx && !dy) return;
                      e.preventDefault();
                      if (dx) rig.setParam(node.id, `${k}x`, Math.max(-10, Math.min(10, v(`${k}x`) + dx)));
                      if (dy) rig.setParam(node.id, `${k}y`, Math.max(-10, Math.min(10, v(`${k}y`) + dy)));
                    }}
                  />
                );
              })}
            </>
          )}
        </div>
      </CabBox>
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
