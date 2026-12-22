// Small pictures for the cab room's choices: each speaker seen from the
// front, each room seen from its doorway. Original drawings of generic
// types, keyed by the order the engine lists them in (CabParts.cpp).
import { useId } from 'react';

interface SpeakerLook {
  frame: string; // the pressed-steel basket's rim
  cone: [string, string]; // paper, centre to edge
  cap: string; // dust cap
  capSize: number;
  ribs: number; // rings pressed into the cone
  dome?: boolean; // a bright metal dome for a cap
}
const speakerLooks: SpeakerLook[] = [
  { frame: '#3a3d43', cone: ['#3b3b3d', '#1b1b1d'], cap: '#232325', capSize: 7.5, ribs: 2 }, // Cab Default
  { frame: '#3f5a45', cone: ['#3a3835', '#191817'], cap: '#b9a57a', capSize: 6, ribs: 3 }, // Warm 25
  { frame: '#8e9299', cone: ['#2b2b2d', '#0f0f10'], cap: '#161617', capSize: 9.5, ribs: 1 }, // Heavy 30
  { frame: '#34558c', cone: ['#5a5148', '#2c2722'], cap: '#c9ccd1', capSize: 6.5, ribs: 4, dome: true }, // Alnico 15
  { frame: '#17181a', cone: ['#9a8663', '#5d4f38'], cap: '#3a3226', capSize: 7, ribs: 3 }, // American 12
  { frame: '#8c2f2a', cone: ['#34363a', '#16171a'], cap: '#26282b', capSize: 8, ribs: 2 }, // Smooth 65
  { frame: '#b9bcc2', cone: ['#1f2022', '#08080a'], cap: '#0f1011', capSize: 10.5, ribs: 5 }, // Bass Neo
  { frame: '#6b6a52', cone: ['#4a4030', '#241e15'], cap: '#8a7750', capSize: 6.5, ribs: 4 }, // Vintage 20
  { frame: '#b08a3a', cone: ['#5d5348', '#2a241f'], cap: '#e4d3a0', capSize: 7.5, ribs: 3, dome: true }, // Alnico 50
  { frame: '#26282c', cone: ['#303236', '#131416'], cap: '#1c1d20', capSize: 8.5, ribs: 4 }, // Ceramic 75
  { frame: '#565b63', cone: ['#3e4044', '#1d1e21'], cap: '#2c2e32', capSize: 7, ribs: 1 }, // Classic 80
  { frame: '#d8ccaa', cone: ['#3b3631', '#1c1916'], cap: '#d8ccaa', capSize: 6.5, ribs: 2 }, // Thick 65
  { frame: '#121316', cone: ['#1c1d20', '#070708'], cap: '#0b0b0c', capSize: 9, ribs: 3 }, // Dark 100
  { frame: '#c9ccd1', cone: ['#8d8778', '#4a463c'], cap: '#e8eaee', capSize: 9.5, ribs: 2, dome: true }, // Bright 120
  { frame: '#3f7f86', cone: ['#37393d', '#17181b'], cap: '#25272b', capSize: 7.5, ribs: 2 }, // Blend 40
  { frame: '#a8512a', cone: ['#33302d', '#141211'], cap: '#1b1918', capSize: 8, ribs: 5 }, // Growl 60
  { frame: '#7c7f86', cone: ['#b7a684', '#7a6b4c'], cap: '#94835f', capSize: 5.5, ribs: 5 }, // Paper 8
  { frame: '#5a4028', cone: ['#7a684c', '#3a2f20'], cap: '#4c3d28', capSize: 6, ribs: 4 }, // Field Coil 12
  { frame: '#2b3f5c', cone: ['#26282c', '#0d0e10'], cap: '#17191c', capSize: 11, ribs: 2 }, // Bass Ceramic
  { frame: '#e2e4e8', cone: ['#2f3135', '#101113'], cap: '#d5d8dc', capSize: 5, ribs: 1, dome: true }, // Full Range
];

export function SpeakerArt({ index }: { index: number }) {
  const id = useId().replace(/:/g, '');
  const k = speakerLooks[index] ?? speakerLooks[0]!;
  return (
    <svg viewBox="-24 -24 48 48" aria-hidden="true">
      <defs>
        <radialGradient id={`${id}c`} cx="50%" cy="50%" r="50%">
          <stop offset="0%" stopColor={k.cone[1]} />
          <stop offset="32%" stopColor={k.cone[0]} />
          <stop offset="100%" stopColor={k.cone[1]} />
        </radialGradient>
        <radialGradient id={`${id}d`} cx="36%" cy="30%" r="80%">
          <stop offset="0%" stopColor="#fff" stopOpacity={k.dome ? 0.95 : 0.28} />
          <stop offset="45%" stopColor={k.cap} />
          <stop offset="100%" stopColor="#000" />
        </radialGradient>
        <linearGradient id={`${id}f`} x1="0" y1="0" x2="1" y2="1">
          <stop offset="0%" stopColor="#fff" stopOpacity="0.5" />
          <stop offset="45%" stopColor="#fff" stopOpacity="0" />
          <stop offset="100%" stopColor="#000" stopOpacity="0.55" />
        </linearGradient>
      </defs>
      {/* Basket rim with its eight mounting holes, then the gasket. */}
      <circle r="23" fill={k.frame} stroke="#000" strokeWidth="0.8" />
      <circle r="23" fill={`url(#${id}f)`} />
      {Array.from({ length: 8 }, (_, i) => {
        const a = (i * Math.PI) / 4 + Math.PI / 8;
        return <circle key={i} cx={21 * Math.cos(a)} cy={21 * Math.sin(a)} r="1" fill="#050505" />;
      })}
      <circle r="19.4" fill="#0b0b0c" />
      {/* Surround and cone. */}
      <circle r="18.4" fill="#1a1a1b" stroke="rgba(255,255,255,0.1)" strokeWidth="0.6" />
      <circle r="16.6" fill={`url(#${id}c)`} />
      {Array.from({ length: k.ribs }, (_, i) => (
        <circle key={i} r={k.capSize + ((16 - k.capSize) * (i + 1)) / (k.ribs + 1)} fill="none" stroke="rgba(0,0,0,0.4)" strokeWidth="0.55" />
      ))}
      <path d="M-11.5 -9.5 A15 15 0 0 1 2 -14.8" fill="none" stroke="rgba(255,255,255,0.16)" strokeWidth="1.4" strokeLinecap="round" />
      {/* Dust cap. */}
      <circle r={k.capSize + 0.7} fill="rgba(0,0,0,0.55)" />
      <circle r={k.capSize} fill={`url(#${id}d)`} />
    </svg>
  );
}

interface RoomLook {
  wall: string;
  side: string;
  floor: string;
  ceiling: string;
  depth: number; // how small the far wall is drawn: 0 close, 1 far
  detail: 'foam' | 'panels' | 'windows' | 'door' | 'stage' | 'hall' | 'tiles' | 'arch';
}
const roomLooks: RoomLook[] = [
  { wall: '#3a3d42', side: '#2c2f33', floor: '#2a2420', ceiling: '#1d1f22', depth: 0.12, detail: 'foam' }, // Booth
  { wall: '#6d5a44', side: '#57483a', floor: '#7a5a38', ceiling: '#3a3129', depth: 0.38, detail: 'panels' }, // Live Room
  { wall: '#7f7a70', side: '#676258', floor: '#8a6a45', ceiling: '#45423c', depth: 0.58, detail: 'windows' }, // Big Studio
  { wall: '#6b6f72', side: '#585c5f', floor: '#4d4f52', ceiling: '#33363a', depth: 0.34, detail: 'door' }, // Garage
  { wall: '#2a1d2c', side: '#1f1622', floor: '#1b1a1d', ceiling: '#121014', depth: 0.5, detail: 'stage' }, // Club
  { wall: '#5d2f2b', side: '#4a2622', floor: '#6c4a2c', ceiling: '#2a1a16', depth: 0.8, detail: 'hall' }, // Concert Hall
  { wall: '#c9d3d6', side: '#aab6ba', floor: '#8f9a9d', ceiling: '#e3e9ea', depth: 0.16, detail: 'tiles' }, // Bathroom
  { wall: '#0c0d0e', side: '#4b4640', floor: '#33302c', ceiling: '#3f3b36', depth: 0.9, detail: 'arch' }, // Tunnel
];

export function RoomArt({ index }: { index: number }) {
  const k = roomLooks[index] ?? roomLooks[0]!;
  // The far wall: a rectangle about the middle, smaller the deeper the room.
  const s = 1 - 0.72 * k.depth;
  const w = 36 * s,
    h = 22 * s;
  const x0 = -w,
    x1 = w,
    y0 = -h - 1,
    y1 = h - 1;
  const far = (u: number, v: number): [number, number] => [x0 + (x1 - x0) * u, y0 + (y1 - y0) * v];
  let detail = null;
  if (k.detail === 'foam')
    detail = Array.from({ length: 24 }, (_, i) => {
      const [x, y] = far(((i % 6) + 0.5) / 6, (Math.floor(i / 6) + 0.5) / 4);
      return (
        <path
          key={i}
          d={`M${x - 3.6} ${y + 3.4}L${x} ${y - 3.4}L${x + 3.6} ${y + 3.4}Z`}
          fill="rgba(0,0,0,0.35)"
          stroke="rgba(255,255,255,0.1)"
          strokeWidth="0.4"
        />
      );
    });
  else if (k.detail === 'panels')
    detail = [0.12, 0.4, 0.68].map((u) => {
      const [x, y] = far(u, 0.14);
      return <rect key={u} x={x} y={y} width={(x1 - x0) * 0.2} height={(y1 - y0) * 0.6} fill="#3d3228" stroke="rgba(255,255,255,0.12)" strokeWidth="0.4" />;
    });
  else if (k.detail === 'windows') {
    const [x, y] = far(0.2, 0.25);
    detail = <rect x={x} y={y} width={(x1 - x0) * 0.6} height={(y1 - y0) * 0.36} fill="#1c2733" stroke="#2a2a2a" strokeWidth="0.8" />;
  } else if (k.detail === 'door')
    detail = Array.from({ length: 5 }, (_, i) => {
      const [x, y] = far(0.14, 0.16 + i * 0.17);
      return <rect key={i} x={x} y={y} width={(x1 - x0) * 0.72} height={(y1 - y0) * 0.15} fill="#8d9195" stroke="rgba(0,0,0,0.5)" strokeWidth="0.4" />;
    });
  else if (k.detail === 'stage')
    detail = (
      <>
        <rect x={x0} y={y1 - (y1 - y0) * 0.2} width={x1 - x0} height={(y1 - y0) * 0.2} fill="#0b0a0c" />
        {[0.2, 0.5, 0.8].map((u, i) => {
          const [x, y] = far(u, 0.04);
          return <path key={u} d={`M${x} ${y}L${x - 5} ${y1 - 3}L${x + 5} ${y1 - 3}Z`} fill={['#ff4d6d', '#ffd24d', '#4dc9ff'][i]} opacity="0.4" />;
        })}
      </>
    );
  else if (k.detail === 'hall')
    detail = (
      <>
        <rect x={x0 + 1} y={y0 + 1.5} width={x1 - x0 - 2} height={(y1 - y0) * 0.66} fill="#1a0f0d" />
        <path d={`M${x0 + 1} ${y0 + 1.5}h${x1 - x0 - 2}l-2.4 5h${-(x1 - x0 - 6.8)}Z`} fill="#8c2a25" />
        <rect x={x0 + 1} y={y1 - (y1 - y0) * 0.3} width={x1 - x0 - 2} height="0.8" fill="#d8b56a" />
      </>
    );
  else if (k.detail === 'tiles')
    detail = (
      <>
        {Array.from({ length: 7 }, (_, i) => (
          <path key={`v${i}`} d={`M${far((i + 1) / 8, 0)[0]} ${y0}V${y1}`} stroke="rgba(0,0,0,0.16)" strokeWidth="0.4" />
        ))}
        {Array.from({ length: 4 }, (_, i) => (
          <path key={`h${i}`} d={`M${x0} ${far(0, (i + 1) / 5)[1]}H${x1}`} stroke="rgba(0,0,0,0.16)" strokeWidth="0.4" />
        ))}
      </>
    );
  return (
    <svg viewBox="-48 -30 96 60" preserveAspectRatio="xMidYMid slice" aria-hidden="true">
      {k.detail === 'arch' ? (
        <>
          {/* A barrel vault running away to a far mouth. */}
          <rect x="-48" y="-30" width="96" height="60" fill={k.side} />
          {[1, 0.74, 0.52, 0.34, 0.2].map((t, i) => (
            <path
              key={t}
              d={`M${-46 * t} ${26 * t}V${-4 * t}A${46 * t} ${30 * t} 0 0 1 ${46 * t} ${-4 * t}V${26 * t}Z`}
              fill={i % 2 ? '#3a3631' : '#47423c'}
              stroke="rgba(0,0,0,0.5)"
              strokeWidth="0.5"
            />
          ))}
          <path d="M-5.6 3.2V-0.5A5.6 3.6 0 0 1 5.6 -0.5V3.2Z" fill="#cfd6da" />
          <path d="M-48 30L-5.6 3.2H5.6L48 30Z" fill={k.floor} opacity="0.85" />
        </>
      ) : (
        <>
          <path d={`M-48 -30H48L${x1} ${y0}H${x0}Z`} fill={k.ceiling} />
          <path d={`M-48 30H48L${x1} ${y1}H${x0}Z`} fill={k.floor} />
          <path d={`M-48 -30L${x0} ${y0}V${y1}L-48 30Z`} fill={k.side} />
          <path d={`M48 -30L${x1} ${y0}V${y1}L48 30Z`} fill={k.side} />
          <path d={`M48 -30L${x1} ${y0}V${y1}L48 30Z`} fill="rgba(0,0,0,0.18)" />
          <rect x={x0} y={y0} width={x1 - x0} height={y1 - y0} fill={k.wall} />
          {detail}
          {/* Floorboards running away from us. */}
          {[-0.75, -0.45, -0.15, 0.15, 0.45, 0.75].map((u) => (
            <path key={u} d={`M${48 * u * 1.3} 30L${x1 * u} ${y1}`} stroke="rgba(0,0,0,0.22)" strokeWidth="0.5" />
          ))}
          <rect x={x0} y={y0} width={x1 - x0} height={y1 - y0} fill="none" stroke="rgba(0,0,0,0.45)" strokeWidth="0.6" />
        </>
      )}
      <rect x="-48" y="-30" width="96" height="60" fill="none" stroke="rgba(0,0,0,0.5)" strokeWidth="1" />
    </svg>
  );
}
