// The cab in its room, with the mics to drag over it.
import { useLayoutEffect, useRef, useState, type DragEvent, type PointerEvent, type RefObject } from 'react';
import type { NodeInfo } from '../bridge/types';
import { useRig } from '../state/rig';
import { CabBox } from './CabBox';
import { coneGains, geometryOf } from './cabGeometry';
import { fitMic, fitRoom, partDrag } from './cabParts';
import { MicArt, OverheadArt, StandArt } from './MicArt';
import { micLooks } from './mics';

// How far to each side of the cab the stands' scene reaches, and how far below the cab's front the floor is.
const STAND_REACH = 190;

const FLOOR_DROP = 30;

export interface Info {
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

interface MicSpot {
  model: number;
  cone: number;
  x: number;
  y: number;
  distance: number;
  muted: boolean;
}

// Where the cones are drawn and the size of the cab's front, measured once laid out.
function useCones(wrap: RefObject<HTMLDivElement | null>, type: string) {
  const [spots, setSpots] = useState<ConeSpot[]>([]);
  const [front, setFront] = useState({ w: 0, h: 0 });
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
  }, [wrap, type]);
  return { spots, front };
}

// Where mic m (0 or 1) and its stand are drawn, in the cab front's own pixels. Mic 1's
// stand is on the floor to the left of the cab, mic 2's to the right; the
// boom runs from the stand's clamp to the mic, which lies along it.
function place(m: number, at: MicSpot, spots: ConeSpot[], front: { w: number; h: number }) {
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
}

// Where the pointer is over the cab, in the front's own pixels, and the nearest cone.
function pointAt(e: { clientX: number; clientY: number }, wrap: HTMLElement | null, spots: ConeSpot[]) {
  const front = wrap?.querySelector<HTMLElement>('.cab-box__front');
  if (!front || !spots.length) return null;
  const rect = front.getBoundingClientRect();
  const scale = rect.width / front.offsetWidth; // the stage is scaled
  const px = (e.clientX - rect.left) / scale;
  const py = (e.clientY - rect.top) / scale;
  let cone = 0;
  spots.forEach((s, i) => {
    if (Math.hypot(px - s.x, py - s.y) < Math.hypot(px - spots[cone]!.x, py - spots[cone]!.y)) cone = i;
  });
  return { px, py, cone };
}

// Both mics on their floor stands, as one drawing over the cab and the floor beside it.
function MicScene({ front, mics }: { front: { w: number; h: number }; mics: ReturnType<typeof place>[] }) {
  return (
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
      {mics.map((g, m) => (
        <g key={m} filter={g.muted ? 'url(#mic-off)' : undefined}>
          <g transform={`translate(${g.px} ${g.py})`}>
            <StandArt drop={g.drop} turn={g.turn} />
          </g>
          <g transform={`translate(${g.mx} ${g.my}) rotate(${g.turn}) scale(${g.scale})`}>
            <MicArt look={micLooks[g.model] ?? 'dynamic'} boom={g.reach / g.scale} />
          </g>
        </g>
      ))}
    </svg>
  );
}

// What is under a part being dragged over the cab: the nearest cone for a speaker, the nearest mic for a mic, the cab for a room.
type Landing = { kind: 'room' } | { kind: 'speaker' | 'mic'; at: number; x: number; y: number; size: number };

function useCabDrop(node: NodeInfo, wrap: RefObject<HTMLDivElement | null>, spots: ConeSpot[], mics: () => { mx: number; my: number; muted: boolean }[]) {
  const rig = useRig();
  const [landing, setLanding] = useState<Landing | null>(null);
  const landingAt = (e: DragEvent): Landing | null => {
    const part = partDrag.current();
    if (!part) return null;
    if (part.kind === 'room') return { kind: 'room' };
    const at = pointAt(e, wrap.current, spots);
    if (!at) return null;
    if (part.kind === 'speaker') return { kind: 'speaker', at: at.cone, x: spots[at.cone]!.x, y: spots[at.cone]!.y, size: spots[at.cone]!.r * 2.9 };
    const [a, b] = mics();
    // Two mics on one cone overlap: the one that is on is the one meant.
    const away = (m: { mx: number; my: number; muted: boolean }) => Math.hypot(at.px - m.mx, at.py - m.my) + (m.muted ? 60 : 0);
    const near = away(a!) <= away(b!) ? 0 : 1;
    return { kind: 'mic', at: near, x: (near ? b! : a!).mx, y: (near ? b! : a!).my, size: 96 };
  };
  const drop = {
    onDragOver: (e: DragEvent) => {
      const next = landingAt(e);
      if (!next) return;
      e.preventDefault();
      e.dataTransfer.dropEffect = 'copy';
      setLanding(next);
    },
    onDragLeave: (e: DragEvent<HTMLElement>) => {
      if (!e.currentTarget.contains(e.relatedTarget as Node)) setLanding(null);
    },
    onDrop: (e: DragEvent) => {
      const part = partDrag.current();
      const at = landingAt(e);
      setLanding(null);
      if (!part || !at) return;
      e.preventDefault();
      const write = (id: string, value: number) => rig.setParam(node.id, id, value);
      if (at.kind === 'room') fitRoom(node, part.index, write);
      else if (at.kind === 'mic') fitMic(node, at.at + 1, part.index, write);
      else write(`speaker${at.at + 1}`, part.index);
    },
  };
  return { landing, drop };
}

// The cabinet with its mics. Mics are dragged by their heads; dropping one
// over another cone moves it there.
export function CabFront({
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
  const { spots, front } = useCones(wrap, node.type);
  const drag = useRef<number | null>(null);
  const geometry = geometryOf(node.status);
  const v = (id: string, fallback = 0) => node.params.find((x) => x.id === id)?.value ?? fallback;

  const mic = (m: number): MicSpot => {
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
  const placed = (m: number) => place(m, mic(m), spots, front);
  const focused = mic(focus);
  const gains = geometry && !focused.muted ? coneGains(geometry, focused.cone, focused.x, focused.y, focused.distance) : [];

  const move = (e: PointerEvent<HTMLElement>, m: number) => {
    const at = pointAt(e, wrap.current, spots);
    if (!at) return;
    const { px, py, cone } = at;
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

  const { landing, drop } = useCabDrop(node, wrap, spots, () => [placed(0), placed(1)]);

  return (
    <div className="cab-scene__cab cab-room__cab" ref={wrap} {...drop}>
      {landing?.kind === 'room' && (
        <span className="absolute -inset-20 z-4 rounded-[16px] pointer-events-none [border:2.5px_solid_#fff] [box-shadow:0_0_26px_rgba(255,255,255,0.5)]" />
      )}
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
          {landing && landing.kind !== 'room' && (
            <span
              className="absolute z-4 [transform:translate(-50%,-50%)] rounded-[50%] pointer-events-none [box-shadow:0_0_0_3px_rgba(255,255,255,0.9),0_0_26px_rgba(255,255,255,0.55),inset_0_0_30px_rgba(255,255,255,0.18)]"
              style={{ left: landing.x, top: landing.y, width: landing.size, height: landing.size }}
            />
          )}
          {spots.length > 0 && front.w > 0 && (
            <>
              <MicScene front={front} mics={[placed(0), placed(1)]} />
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
