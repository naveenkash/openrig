// The cab room's microphones, drawn as vector art: a close mic in its clip on
// a boom stand, and the room's pair hung from a stereo bar. Original
// drawings of generic mic types, not of any maker's product.
import { useId, type ReactNode } from 'react';

export type MicLook = 'dynamic' | 'broad' | 'condenser' | 'ribbon' | 'vintage' | 'pencil';

// Each drawing points up the page with its capsule at the origin; the stand
// runs on down the same line, so the two always meet however the mic turns.
interface Shape {
  clipWidth: number; // the body's width where the clip holds it
  tail: number; // where the body ends and the connector begins
}
const shapes: Record<MicLook, Shape> = {
  dynamic: { clipWidth: 20, tail: 100 },
  broad: { clipWidth: 34, tail: 96 },
  condenser: { clipWidth: 38, tail: 104 },
  ribbon: { clipWidth: 14, tail: 100 },
  vintage: { clipWidth: 14, tail: 100 },
  pencil: { clipWidth: 16, tail: 108 },
};

function Metal({ id, stops }: { id: string; stops: [number, string][] }) {
  return (
    <linearGradient id={id} x1="0" x2="1" y1="0" y2="0">
      {stops.map(([at, colour]) => (
        <stop key={at} offset={`${at}%`} stopColor={colour} />
      ))}
    </linearGradient>
  );
}

const steel: [number, string][] = [
  [0, '#141516'],
  [22, '#5a5d63'],
  [40, '#b4b8be'],
  [52, '#e9ebee'],
  [66, '#7b7f86'],
  [100, '#1a1b1d'],
];
const charcoal: [number, string][] = [
  [0, '#070708'],
  [26, '#2d2f33'],
  [42, '#6a6e75'],
  [50, '#8b8f96'],
  [64, '#2a2c30'],
  [100, '#060607'],
];
const brass: [number, string][] = [
  [0, '#3d2f12'],
  [24, '#a98d45'],
  [42, '#f0dfa6'],
  [52, '#fff6d6'],
  [68, '#9a7f3b'],
  [100, '#33270e'],
];
const rubber: [number, string][] = [
  [0, '#050505'],
  [35, '#26272a'],
  [50, '#3a3c40'],
  [70, '#17181a'],
  [100, '#030303'],
];

// The looks in the order the engine lists its mic models (BuiltInCab.cpp).
export const micLooks: MicLook[] = ['dynamic', 'condenser', 'ribbon', 'broad', 'pencil', 'vintage'];

// A mic on its own, in its clip, for a list.
export function MicThumb({ index }: { index: number }) {
  return (
    <svg viewBox="-34 -52 68 190" aria-hidden="true">
      <MicArt look={micLooks[index] ?? 'dynamic'} />
    </svg>
  );
}

// One close mic on the end of its boom (with no `boom`, the mic alone), as a group for the scene's svg. The
// capsule is at the origin and the boom runs down the page for `boom` units,
// to the stand's clamp.
export function MicArt({ look, boom }: { look: MicLook; boom?: number }) {
  const id = useId().replace(/:/g, '');
  const u = (name: string) => `${id}-${name}`;
  const f = (name: string) => `url(#${u(name)})`;
  const shape = shapes[look];
  const clipTop = shape.tail - 40;
  const half = shape.clipWidth / 2;

  let mic: ReactNode;
  if (look === 'dynamic') {
    mic = (
      <>
        {/* Tapered handle. */}
        <path d="M-12 22 L12 22 L8.5 100 L-8.5 100 Z" fill={f('charcoal')} />
        <path d="M-9.5 26 L-7 98" stroke="rgba(255,255,255,0.22)" strokeWidth="1.2" strokeLinecap="round" />
        <rect x="-9" y="92" width="18" height="2" fill="rgba(0,0,0,0.6)" />
        {/* Grille: a slotted cylinder with a cap and a collar. */}
        <rect x="-15" y="-21" width="30" height="42" rx="5" fill={f('steel')} />
        <rect x="-15" y="-21" width="30" height="42" rx="5" fill={f('slotsV')} />
        <rect x="-15" y="-21" width="30" height="42" rx="5" fill="none" stroke="#0c0c0d" strokeWidth="1.2" />
        <rect x="-15.5" y="-24" width="31" height="7" rx="3.5" fill={f('charcoal')} stroke="#050505" strokeWidth="0.8" />
        <rect x="-11" y="-22.6" width="22" height="1.4" rx="0.7" fill="rgba(255,255,255,0.28)" />
        <rect x="-14" y="19" width="28" height="6" rx="2" fill={f('rubber')} />
        <rect x="-14" y="21.4" width="28" height="0.9" fill="rgba(255,255,255,0.18)" />
      </>
    );
  } else if (look === 'broad') {
    mic = (
      <>
        <rect x="-17" y="-32" width="34" height="128" rx="15" fill={f('charcoal')} />
        {/* The long slotted windscreen. */}
        <rect x="-14" y="-27" width="28" height="56" rx="12" fill="#0a0a0b" />
        <rect x="-14" y="-27" width="28" height="56" rx="12" fill={f('slotsH')} />
        <rect x="-17" y="31" width="34" height="5" fill={f('steel')} />
        <rect x="-17" y="31" width="34" height="5" fill="rgba(0,0,0,0.25)" />
        {/* Tone switches. */}
        <rect x="-8" y="48" width="6" height="9" rx="1" fill="#050505" />
        <rect x="-7" y="49" width="4" height="4" rx="0.8" fill="#8f9399" />
        <rect x="2" y="48" width="6" height="9" rx="1" fill="#050505" />
        <rect x="3" y="52" width="4" height="4" rx="0.8" fill="#8f9399" />
        <path d="M-12.5 -18 L-12.5 84" stroke="rgba(255,255,255,0.16)" strokeWidth="1.4" strokeLinecap="round" />
        <rect x="-17" y="84" width="34" height="1.4" fill="rgba(0,0,0,0.65)" />
      </>
    );
  } else if (look === 'condenser') {
    mic = (
      <>
        {/* Body, with its badge and switches. */}
        <path d="M-19 26 L19 26 L19 90 Q19 104 8 104 L-8 104 Q-19 104 -19 90 Z" fill={f('brass')} />
        <rect x="-19" y="26" width="38" height="3" fill="rgba(0,0,0,0.45)" />
        <rect x="-19" y="88" width="38" height="1.6" fill="rgba(0,0,0,0.4)" />
        <rect x="-8" y="40" width="16" height="10" rx="2" fill="#1b160a" stroke="rgba(255,240,190,0.5)" strokeWidth="0.7" />
        <rect x="-5" y="44.3" width="10" height="1.4" rx="0.7" fill="rgba(255,236,170,0.75)" />
        <rect x="-10" y="62" width="7" height="4" rx="1" fill="#17130a" />
        <rect x="-9.4" y="62.6" width="3" height="2.8" rx="0.6" fill="#d8c483" />
        <rect x="3" y="62" width="7" height="4" rx="1" fill="#17130a" />
        <rect x="6.4" y="62.6" width="3" height="2.8" rx="0.6" fill="#d8c483" />
        {/* Head basket: mesh over the capsule. */}
        <rect x="-21" y="-36" width="42" height="64" rx="17" fill="#1a1710" />
        <circle cx="0" cy="-6" r="14" fill="#0c0b08" />
        <circle cx="0" cy="-6" r="13" fill="none" stroke="#b79c55" strokeWidth="1.6" />
        <circle cx="0" cy="-6" r="10.5" fill={f('diaphragm')} />
        <rect x="-21" y="-36" width="42" height="64" rx="17" fill={f('mesh')} />
        <rect x="-21" y="-36" width="42" height="64" rx="17" fill={f('basketShine')} />
        <rect x="-21" y="-36" width="42" height="64" rx="17" fill="none" stroke={f('brass')} strokeWidth="3" />
        <path d="M-21 -4 L21 -4" stroke={f('brass')} strokeWidth="2.2" />
      </>
    );
  } else if (look === 'ribbon' || look === 'vintage') {
    const skin = look === 'vintage' ? 'brass' : 'steel';
    mic = (
      <>
        {/* Stem and swivel below the body. */}
        <rect x="-6" y="72" width="12" height="28" rx="2" fill={f('charcoal')} />
        <rect x="-8" y="72" width="16" height="6" rx="2" fill={f(skin)} />
        {/* The long body, slotted both sides of the ribbon. */}
        <rect x="-16" y="-46" width="32" height="122" rx="14" fill={f(skin)} />
        <rect x="-12" y="-38" width="24" height="84" rx="10" fill="#08080a" />
        <rect x="-1.2" y="-34" width="2.4" height="76" fill={f('ribbon')} />
        <rect x="-12" y="-38" width="24" height="84" rx="10" fill={f(look === 'vintage' ? 'slotsV' : 'slotsH')} />
        <rect x="-12" y="-38" width="24" height="84" rx="10" fill="none" stroke="rgba(0,0,0,0.7)" strokeWidth="1" />
        <rect x="-16" y="49" width="32" height="6" fill={f('charcoal')} />
        <rect x="-16" y="50.6" width="32" height="1" fill="rgba(255,255,255,0.3)" />
        <rect x="-16" y="-46" width="32" height="122" rx="14" fill="none" stroke="rgba(0,0,0,0.55)" strokeWidth="0.8" />
        <circle cx="0" cy="64" r="2.6" fill="#0a0a0b" stroke="rgba(255,255,255,0.35)" strokeWidth="0.6" />
      </>
    );
  } else {
    mic = (
      <>
        <rect x="-8" y="6" width="16" height="102" rx="2" fill={f('steel')} />
        <rect x="-8" y="30" width="16" height="1.2" fill="rgba(0,0,0,0.5)" />
        <rect x="-8" y="33" width="16" height="0.8" fill="rgba(0,0,0,0.35)" />
        <rect x="-2.5" y="46" width="5" height="8" rx="1" fill="#101113" />
        <rect x="-1.6" y="47" width="3.2" height="3" rx="0.6" fill="#a9adb3" />
        {/* Capsule: side vents and a mesh end. */}
        <rect x="-8.6" y="-18" width="17.2" height="26" rx="2.5" fill={f('steel')} />
        <rect x="-8.6" y="-18" width="17.2" height="26" rx="2.5" fill="none" stroke="rgba(0,0,0,0.55)" strokeWidth="0.8" />
        {[-6, -2.5, 1].map((y) => (
          <rect key={y} x="-6.4" y={y} width="12.8" height="1.7" rx="0.85" fill="#060607" />
        ))}
        <rect x="-7.4" y="-19.5" width="14.8" height="4.5" rx="2" fill="#17181a" />
        <rect x="-7.4" y="-19.5" width="14.8" height="4.5" rx="2" fill={f('mesh')} />
        <rect x="-8.6" y="6" width="17.2" height="1.6" fill="rgba(0,0,0,0.6)" />
      </>
    );
  }

  return (
    <g>
      <defs>
        <Metal id={u('steel')} stops={steel} />
        <Metal id={u('charcoal')} stops={charcoal} />
        <Metal id={u('brass')} stops={brass} />
        <Metal id={u('rubber')} stops={rubber} />
        <linearGradient id={u('ribbon')} x1="0" x2="0" y1="0" y2="1">
          <stop offset="0%" stopColor="#8d9096" />
          <stop offset="50%" stopColor="#e2e4e7" />
          <stop offset="100%" stopColor="#7c8086" />
        </linearGradient>
        <radialGradient id={u('diaphragm')} cx="38%" cy="32%" r="80%">
          <stop offset="0%" stopColor="#fff3c4" />
          <stop offset="45%" stopColor="#c7a955" />
          <stop offset="100%" stopColor="#5c4819" />
        </radialGradient>
        <linearGradient id={u('basketShine')} x1="0" x2="1" y1="0" y2="0">
          <stop offset="0%" stopColor="rgba(0,0,0,0.55)" />
          <stop offset="34%" stopColor="rgba(255,255,255,0.0)" />
          <stop offset="44%" stopColor="rgba(255,255,255,0.3)" />
          <stop offset="58%" stopColor="rgba(255,255,255,0.0)" />
          <stop offset="100%" stopColor="rgba(0,0,0,0.6)" />
        </linearGradient>
        <pattern id={u('slotsV')} width="4" height="4" patternUnits="userSpaceOnUse">
          <rect width="2" height="4" fill="rgba(0,0,0,0.72)" />
          <rect x="2" width="0.6" height="4" fill="rgba(255,255,255,0.25)" />
        </pattern>
        <pattern id={u('slotsH')} width="4" height="4" patternUnits="userSpaceOnUse">
          <rect width="4" height="2.2" fill="rgba(0,0,0,0.78)" />
          <rect y="2.2" width="4" height="1.8" fill="rgba(150,154,160,0.85)" />
          <rect y="2.2" width="4" height="0.5" fill="rgba(255,255,255,0.35)" />
        </pattern>
        <pattern id={u('mesh')} width="3" height="3" patternUnits="userSpaceOnUse" patternTransform="rotate(45)">
          <rect width="3" height="3" fill="rgba(0,0,0,0)" />
          <rect width="3" height="1" fill="rgba(214,208,186,0.7)" />
          <rect width="1" height="3" fill="rgba(214,208,186,0.7)" />
          <rect width="1" height="1" fill="rgba(255,255,255,0.55)" />
        </pattern>
      </defs>

      {boom !== undefined && (
        <>
          {/* The boom arm, from the mic's clip to the stand's clamp. */}
          <rect x="-3.5" y={shape.tail - 14} width="7" height={Math.max(0, boom - shape.tail + 14)} fill={f('steel')} />

          {/* The cable: out of the connector, looped once, then tied along the boom. */}
          {[4.2, 1].map((width) => (
            <path
              key={width}
              d={`M0 ${shape.tail + 26} C 2 ${shape.tail + 44}, 16 ${shape.tail + 44}, 14 ${shape.tail + 62} S 6.5 ${shape.tail + 84}, 6.5 ${Math.min(boom - 6, shape.tail + 104)} L 6.5 ${boom - 6}`}
              fill="none"
              stroke={width > 2 ? '#060606' : 'rgba(255,255,255,0.14)'}
              strokeWidth={width}
              strokeLinecap="round"
              transform={width > 2 ? undefined : 'translate(-0.9 0)'}
            />
          ))}
          {[0.45, 0.8].map((at) => {
            const y = shape.tail + 104 + (boom - shape.tail - 120) * at;
            return y < boom - 14 && y > shape.tail + 100 ? (
              <rect key={at} x="-5.5" y={y} width="15" height="4" rx="1.5" fill="#0c0c0d" stroke="rgba(255,255,255,0.12)" strokeWidth="0.5" />
            ) : null;
          })}
        </>
      )}

      {/* Connector and strain relief on the end of the mic. */}
      <rect x="-7.5" y={shape.tail - 1} width="15" height="17" rx="2" fill={f('charcoal')} />
      <rect x="-7.5" y={shape.tail + 3} width="15" height="1.1" fill="rgba(255,255,255,0.22)" />
      <rect x="-3.2" y={shape.tail + 6} width="6.4" height="4" rx="1" fill="#b9bdc3" />
      <path d={`M-5 ${shape.tail + 16} L5 ${shape.tail + 16} L3 ${shape.tail + 28} L-3 ${shape.tail + 28} Z`} fill={f('rubber')} />
      {[19, 22, 25].map((dy) => (
        <rect key={dy} x="-4.2" y={shape.tail + dy} width="8.4" height="0.9" fill="rgba(255,255,255,0.1)" />
      ))}

      {mic}

      {/* The clip that holds it, with the swivel and its thumbscrew. */}
      <rect x={-half - 3.5} y={clipTop} width={shape.clipWidth + 7} height="20" rx="4.5" fill={f('rubber')} />
      <rect x={-half - 3.5} y={clipTop + 2.2} width={shape.clipWidth + 7} height="1" fill="rgba(255,255,255,0.2)" />
      <rect x={-half - 3.5} y={clipTop + 16.5} width={shape.clipWidth + 7} height="1" fill="rgba(0,0,0,0.7)" />
      <rect x={half + 3} y={clipTop + 5} width="9" height="10" rx="2" fill={f('rubber')} />
      <circle cx={half + 15} cy={clipTop + 10} r="6.5" fill={f('charcoal')} stroke="#040404" strokeWidth="0.8" />
      <circle cx={half + 15} cy={clipTop + 10} r="6.5" fill="none" stroke="rgba(255,255,255,0.3)" strokeWidth="1.6" strokeDasharray="1.2 1.5" />
      <circle cx={half + 15} cy={clipTop + 10} r="2.2" fill="#b4b8be" />
    </g>
  );
}

// The floor stand a boom hangs from: a tripod, an upright in two sections, the
// clamp the boom passes through, and the boom's short tail with its
// counterweight. Drawn about the clamp at the origin; `drop` is how far below
// it the floor is, `turn` the boom's angle (degrees, as MicArt is turned).
export function StandArt({ drop, turn }: { drop: number; turn: number }) {
  const id = useId().replace(/:/g, '');
  const u = (name: string) => `${id}-${name}`;
  const f = (name: string) => `url(#${u(name)})`;
  const mid = drop * 0.46;
  return (
    <g>
      <defs>
        <Metal id={u('steel')} stops={steel} />
        <Metal id={u('charcoal')} stops={charcoal} />
        <Metal id={u('rubber')} stops={rubber} />
      </defs>
      {/* Tripod: two legs out to the sides, one toward us, each on a rubber foot. */}
      <ellipse cx="0" cy={drop + 5} rx="66" ry="7" fill="rgba(0,0,0,0.45)" />
      {[
        [-60, 2],
        [60, 2],
        [14, 13],
      ].map(([x, y]) => (
        <g key={x}>
          <path d={`M0 ${drop - 22} L${x} ${drop + y!}`} stroke="#050506" strokeWidth="7.5" strokeLinecap="round" />
          <path d={`M0 ${drop - 22} L${x} ${drop + y!}`} stroke="#3b3d42" strokeWidth="4" strokeLinecap="round" />
          <path d={`M${x! * 0.08} ${drop - 21.4} L${x! * 0.96} ${drop + y! - 1.6}`} stroke="rgba(255,255,255,0.22)" strokeWidth="1" strokeLinecap="round" />
          <rect x={x! - 6} y={drop + y! - 3.5} width="12" height="8" rx="3.5" fill={f('rubber')} stroke="#000" strokeWidth="0.6" />
        </g>
      ))}
      {/* The upright: a wide lower tube, a locking collar, a narrower upper one. */}
      <rect x="-5.5" y={mid} width="11" height={drop - mid - 14} fill={f('charcoal')} />
      <rect x="-3.6" y="6" width="7.2" height={mid} fill={f('steel')} />
      <rect x="-7.5" y={mid - 5} width="15" height="18" rx="3" fill={f('rubber')} />
      {[0, 4, 8].map((dy) => (
        <rect key={dy} x="-7.5" y={mid - 1 + dy} width="15" height="0.9" fill="rgba(255,255,255,0.13)" />
      ))}
      <rect x="-8.5" y={drop - 30} width="17" height="16" rx="3.5" fill={f('rubber')} stroke="#000" strokeWidth="0.6" />
      {/* The cable, off the boom and down the upright to the floor. */}
      <path
        d={`M5 2 C 13 ${drop * 0.2}, 4 ${drop * 0.3}, 7 ${drop * 0.5} S 9 ${drop * 0.8}, 6 ${drop - 30} L 22 ${drop + 7}`}
        fill="none"
        stroke="#060606"
        strokeWidth="3.6"
        strokeLinecap="round"
        strokeLinejoin="round"
      />
      {/* The boom's tail beyond the clamp, and its counterweight. */}
      <g transform={`rotate(${turn})`}>
        <rect x="-3.5" y="-4" width="7" height="62" fill={f('steel')} />
        <rect x="-7.5" y="40" width="15" height="26" rx="4" fill={f('charcoal')} stroke="#040404" strokeWidth="0.7" />
        <rect x="-7.5" y="45" width="15" height="1" fill="rgba(255,255,255,0.18)" />
      </g>
      {/* The clamp, with its T-handle. */}
      <circle r="10.5" fill={f('charcoal')} stroke="#030303" strokeWidth="0.9" />
      <circle r="10.5" fill="none" stroke="rgba(255,255,255,0.22)" strokeWidth="1.2" strokeDasharray="1.4 1.8" />
      <circle r="3.6" fill="#b4b8be" stroke="#1a1b1d" strokeWidth="0.8" />
      <rect x="-13" y="-20" width="26" height="5.5" rx="2.7" fill={f('rubber')} stroke="#000" strokeWidth="0.5" />
      <rect x="-2" y="-16" width="4" height="8" fill="#17181a" />
    </g>
  );
}

// The room's pair: two small condensers hung from a stereo bar on a drop
// from the ceiling. The lamps on the mics light when the room is on.
export function OverheadArt() {
  const id = useId().replace(/:/g, '');
  const u = (name: string) => `${id}-${name}`;
  const f = (name: string) => `url(#${u(name)})`;
  const hung = (x: number, turn: number) => (
    <g key={x} className="overheads__hung" transform={`rotate(${turn} ${x} 22)`}>
      {/* Swivel under the slider, and the cable up over the bar. */}
      <rect x={x - 2.5} y="22" width="5" height="12" fill={f('steel')} />
      <circle cx={x} cy="31" r="5" fill={f('charcoal')} stroke="#040404" strokeWidth="0.7" />
      <circle cx={x} cy="31" r="1.6" fill="#b4b8be" />
      {/* Connector, body, capsule. */}
      <rect x={x - 6} y="34" width="12" height="13" rx="1.6" fill={f('charcoal')} />
      <rect x={x - 6} y="37.5" width="12" height="0.9" fill="rgba(255,255,255,0.22)" />
      <rect x={x - 8} y="46" width="16" height="50" rx="1.8" fill={f('steel')} />
      <rect x={x - 8} y="70" width="16" height="1.1" fill="rgba(0,0,0,0.5)" />
      <rect x={x - 8} y="72.6" width="16" height="0.7" fill="rgba(0,0,0,0.35)" />
      <circle className="overheads__lamp" cx={x} cy="80" r="2.3" />
      <rect x={x - 8.6} y="95" width="17.2" height="19" rx="2.4" fill={f('steel')} />
      <rect x={x - 8.6} y="95" width="17.2" height="19" rx="2.4" fill="none" stroke="rgba(0,0,0,0.55)" strokeWidth="0.8" />
      {[99, 102.4, 105.8].map((y) => (
        <rect key={y} x={x - 6.4} y={y} width="12.8" height="1.6" rx="0.8" fill="#060607" />
      ))}
      <rect x={x - 7.4} y="111" width="14.8" height="4.6" rx="2" fill="#17181a" />
      <rect x={x - 7.4} y="111" width="14.8" height="4.6" rx="2" fill={f('mesh')} />
      {/* The clip around the body. */}
      <rect x={x - 11} y="50" width="22" height="14" rx="4" fill={f('rubber')} />
      <rect x={x - 11} y="52" width="22" height="0.9" fill="rgba(255,255,255,0.2)" />
    </g>
  );
  const cable = (x: number, way: number) =>
    `M${x + way * 2} 40 C ${x + way * 22} 34, ${x + way * 22} 6, ${x + way * 6} 8.5 L ${170 + way * -6} 8.5 C 171 8, 173.5 4, 173.5 -6 L 173.5 -400`;
  return (
    <svg className="overheads__art" viewBox="0 0 340 120" width="340" height="120" aria-hidden="true">
      <defs>
        <Metal id={u('steel')} stops={steel} />
        <Metal id={u('charcoal')} stops={charcoal} />
        <Metal id={u('rubber')} stops={rubber} />
        <linearGradient id={u('bar')} x1="0" x2="0" y1="0" y2="1">
          <stop offset="0%" stopColor="#d5d8dc" />
          <stop offset="28%" stopColor="#9a9ea5" />
          <stop offset="62%" stopColor="#5c6066" />
          <stop offset="100%" stopColor="#1e1f22" />
        </linearGradient>
        <pattern id={u('ticks')} width="8" height="4" patternUnits="userSpaceOnUse">
          <rect width="0.8" height="2.4" fill="rgba(0,0,0,0.5)" />
        </pattern>
        <pattern id={u('mesh')} width="3" height="3" patternUnits="userSpaceOnUse" patternTransform="rotate(45)">
          <rect width="3" height="1" fill="rgba(214,214,214,0.7)" />
          <rect width="1" height="3" fill="rgba(214,214,214,0.7)" />
        </pattern>
      </defs>

      {/* The drop from the ceiling. */}
      <rect x="166.5" y="-600" width="7" height="612" fill={f('steel')} />
      {[81, 259].map((x) => (
        <path key={x} d={cable(x, x < 170 ? 1 : -1)} fill="none" stroke="#060606" strokeWidth="2.6" strokeLinecap="round" />
      ))}

      {[hung(81, 14), hung(259, -14)]}

      {/* The bar: a slotted rail with a scale, end caps and two sliders. */}
      <rect x="12" y="11" width="316" height="10" rx="2" fill={f('bar')} />
      <rect x="12" y="11" width="316" height="1" fill="rgba(255,255,255,0.55)" />
      <rect x="30" y="12.4" width="280" height="2.6" fill={f('ticks')} />
      <rect x="36" y="16" width="108" height="2.2" rx="1.1" fill="#08080a" />
      <rect x="196" y="16" width="108" height="2.2" rx="1.1" fill="#08080a" />
      <rect x="9" y="10" width="7" height="12" rx="2" fill={f('rubber')} />
      <rect x="324" y="10" width="7" height="12" rx="2" fill={f('rubber')} />
      {[81, 259].map((x) => (
        <g key={x}>
          <rect x={x - 10} y="8" width="20" height="16" rx="2.5" fill={f('charcoal')} stroke="#040404" strokeWidth="0.7" />
          <rect x={x - 10} y="9.4" width="20" height="0.9" fill="rgba(255,255,255,0.25)" />
          <rect x={x - 5} y="1.5" width="10" height="7" rx="1.6" fill={f('rubber')} />
          {[-3, -1, 1, 3].map((dx) => (
            <rect key={dx} x={x + dx - 0.4} y="2" width="0.8" height="6" fill="rgba(255,255,255,0.2)" />
          ))}
        </g>
      ))}
      {/* Where the bar is clamped to the drop, with its locking knob. */}
      <rect x="155" y="4" width="30" height="24" rx="3.5" fill={f('charcoal')} stroke="#040404" strokeWidth="0.8" />
      <rect x="155" y="5.6" width="30" height="1" fill="rgba(255,255,255,0.25)" />
      <circle cx="170" cy="16" r="6.5" fill={f('rubber')} stroke="#040404" strokeWidth="0.7" />
      <circle cx="170" cy="16" r="6.5" fill="none" stroke="rgba(255,255,255,0.28)" strokeWidth="1.6" strokeDasharray="1.2 1.5" />
      <circle cx="170" cy="16" r="2.2" fill="#b4b8be" />
    </svg>
  );
}
