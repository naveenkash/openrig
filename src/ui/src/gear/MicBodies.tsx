// The bodies of the cab room's microphones: each points up the page with its
// capsule at the origin. Original drawings of generic mic types, not of any
// maker's product. MicArt.tsx adds the clip, the connector and the boom.
import type { ReactElement } from 'react';

// Fills by name: the gradients and patterns MicArt defines.
type Fill = (name: string) => string;

function dynamic(f: Fill) {
  return (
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
}

function broad(f: Fill) {
  return (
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
}

function condenser(f: Fill) {
  return (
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
}

function ribbon(f: Fill, skin: 'brass' | 'steel', slots: 'slotsV' | 'slotsH') {
  return (
    <>
      {/* Stem and swivel below the body. */}
      <rect x="-6" y="72" width="12" height="28" rx="2" fill={f('charcoal')} />
      <rect x="-8" y="72" width="16" height="6" rx="2" fill={f(skin)} />
      {/* The long body, slotted both sides of the ribbon. */}
      <rect x="-16" y="-46" width="32" height="122" rx="14" fill={f(skin)} />
      <rect x="-12" y="-38" width="24" height="84" rx="10" fill="#08080a" />
      <rect x="-1.2" y="-34" width="2.4" height="76" fill={f('ribbon')} />
      <rect x="-12" y="-38" width="24" height="84" rx="10" fill={f(slots)} />
      <rect x="-12" y="-38" width="24" height="84" rx="10" fill="none" stroke="rgba(0,0,0,0.7)" strokeWidth="1" />
      <rect x="-16" y="49" width="32" height="6" fill={f('charcoal')} />
      <rect x="-16" y="50.6" width="32" height="1" fill="rgba(255,255,255,0.3)" />
      <rect x="-16" y="-46" width="32" height="122" rx="14" fill="none" stroke="rgba(0,0,0,0.55)" strokeWidth="0.8" />
      <circle cx="0" cy="64" r="2.6" fill="#0a0a0b" stroke="rgba(255,255,255,0.35)" strokeWidth="0.6" />
    </>
  );
}

function pencil(f: Fill) {
  return (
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

// A side-address dynamic: a flat, square-shouldered body with the grille on its face.
function side(f: Fill) {
  return (
    <>
      <path d="M-17 -30 Q-17 -36 -11 -36 L11 -36 Q17 -36 17 -30 L17 44 L10 96 L-10 96 L-17 44 Z" fill={f('charcoal')} />
      <rect x="-13" y="-31" width="26" height="44" rx="4" fill="#0a0a0b" />
      <rect x="-13" y="-31" width="26" height="44" rx="4" fill={f('mesh')} />
      <rect x="-13" y="-31" width="26" height="44" rx="4" fill="none" stroke={f('steel')} strokeWidth="1.8" />
      <rect x="-13" y="-10.5" width="26" height="2.4" fill={f('steel')} />
      <rect x="-9" y="24" width="18" height="9" rx="1.5" fill="#0c0c0d" stroke="rgba(255,255,255,0.25)" strokeWidth="0.6" />
      <path d="M-13.5 40 L-8 92" stroke="rgba(255,255,255,0.18)" strokeWidth="1.2" strokeLinecap="round" />
    </>
  );
}

// A large kick-drum dynamic: a wide egg of a head on a short neck.
function kick(f: Fill) {
  return (
    <>
      <path d="M-12 40 L12 40 L9.5 100 L-9.5 100 Z" fill={f('charcoal')} />
      <path d="M0 -40 C24 -40 29 -14 27 10 C26 32 16 46 0 46 C-16 46 -26 32 -27 10 C-29 -14 -24 -40 0 -40 Z" fill={f('steel')} />
      <path d="M0 -36 C20 -36 25 -14 24 6 L-24 6 C-25 -14 -20 -36 0 -36 Z" fill="#101113" />
      <path d="M0 -36 C20 -36 25 -14 24 6 L-24 6 C-25 -14 -20 -36 0 -36 Z" fill={f('mesh')} />
      <rect x="-27" y="5" width="54" height="7" rx="2" fill={f('charcoal')} />
      <rect x="-27" y="6.6" width="54" height="1" fill="rgba(255,255,255,0.3)" />
      <rect x="-11" y="44" width="22" height="6" rx="2" fill={f('rubber')} />
    </>
  );
}

// A broadcast dynamic: a long, plain barrel behind a thick foam windscreen.
function broadcast(f: Fill) {
  return (
    <>
      <rect x="-15" y="8" width="30" height="90" rx="4" fill={f('charcoal')} />
      <rect x="-15" y="80" width="30" height="1.4" fill="rgba(0,0,0,0.65)" />
      <rect x="-19" y="-38" width="38" height="56" rx="15" fill="#19191b" />
      <rect x="-19" y="-38" width="38" height="56" rx="15" fill={f('basketShine')} opacity="0.55" />
      {[-27, -17, -7, 3].map((y, row) =>
        [-12, -4, 4, 12].map((x) => <circle key={`${x}${y}`} cx={x + (row % 2) * 2 - 1} cy={y} r="1.3" fill="rgba(0,0,0,0.6)" />),
      )}
      <rect x="-15.5" y="17" width="31" height="3.4" fill={f('steel')} />
      <rect x="-6" y="34" width="12" height="16" rx="2" fill="#0c0c0d" stroke="rgba(255,255,255,0.2)" strokeWidth="0.6" />
    </>
  );
}

// A transistor condenser: a matt block with a wedge of mesh on top.
function warm(f: Fill) {
  return (
    <>
      <path d="M-20 22 L20 22 L20 98 Q20 104 14 104 L-14 104 Q-20 104 -20 98 Z" fill={f('charcoal')} />
      <path d="M-20 22 L-15 -34 Q-14 -39 -9 -39 L9 -39 Q14 -39 15 -34 L20 22 Z" fill="#121214" />
      <circle cx="0" cy="-5" r="12" fill="none" stroke="#8d9096" strokeWidth="1.4" />
      <circle cx="0" cy="-5" r="10" fill={f('diaphragm')} />
      <path d="M-20 22 L-15 -34 Q-14 -39 -9 -39 L9 -39 Q14 -39 15 -34 L20 22 Z" fill={f('mesh')} stroke={f('steel')} strokeWidth="2.4" />
      <rect x="-20" y="21" width="40" height="3.4" fill={f('steel')} />
      <circle cx="0" cy="42" r="4.6" fill="#0b0b0c" stroke="rgba(255,255,255,0.35)" strokeWidth="0.8" />
      <rect x="-10" y="56" width="20" height="1.4" rx="0.7" fill="rgba(255,255,255,0.4)" />
    </>
  );
}

// A tube condenser: a tall polished cylinder under a round-topped basket.
function tube(f: Fill) {
  return (
    <>
      <rect x="-18" y="16" width="36" height="88" rx="3" fill={f('steel')} />
      <path d="M-18 18 L-18 -22 Q-18 -42 0 -42 Q18 -42 18 -22 L18 18 Z" fill="#15140f" />
      <circle cx="0" cy="-10" r="12" fill="none" stroke="#b79c55" strokeWidth="1.5" />
      <circle cx="0" cy="-10" r="10" fill={f('diaphragm')} />
      <path d="M-18 18 L-18 -22 Q-18 -42 0 -42 Q18 -42 18 -22 L18 18 Z" fill={f('mesh')} />
      <path d="M-18 18 L-18 -22 Q-18 -42 0 -42 Q18 -42 18 -22 L18 18 Z" fill={f('basketShine')} stroke={f('steel')} strokeWidth="2" />
      <rect x="-19" y="14" width="38" height="6" rx="1.5" fill={f('brass')} />
      <rect x="-19" y="92" width="38" height="4" rx="1.5" fill={f('brass')} />
      {/* The tube glows behind a small window. */}
      <rect x="-5" y="36" width="10" height="20" rx="5" fill="#1a0c04" stroke="rgba(0,0,0,0.7)" strokeWidth="0.8" />
      <ellipse cx="0" cy="47" rx="2.6" ry="6" fill="#ff9a3c" opacity="0.85" />
    </>
  );
}

// A modern ribbon: a short, dark barrel with one wide window.
function activeRibbon(f: Fill) {
  return (
    <>
      <rect x="-13" y="-34" width="26" height="130" rx="6" fill={f('charcoal')} />
      <rect x="-9.5" y="-27" width="19" height="52" rx="3" fill="#060607" />
      <rect x="-1.4" y="-24" width="2.8" height="46" fill={f('ribbon')} />
      <rect x="-9.5" y="-27" width="19" height="52" rx="3" fill={f('mesh')} opacity="0.7" />
      <rect x="-13" y="32" width="26" height="3" fill={f('brass')} />
      <circle cx="0" cy="46" r="2.2" fill="#5fd0ff" />
      <path d="M-9.6 -30 L-9.6 88" stroke="rgba(255,255,255,0.14)" strokeWidth="1.2" strokeLinecap="round" />
    </>
  );
}

// A harp player's bullet: a round shell with bars across its mouth.
function bullet(f: Fill) {
  return (
    <>
      <path d="M-11 34 L11 34 L7 98 L-7 98 Z" fill={f('charcoal')} />
      <path d="M0 -30 C20 -30 25 -16 25 0 C25 22 14 40 0 40 C-14 40 -25 22 -25 0 C-25 -16 -20 -30 0 -30 Z" fill={f('steel')} />
      <ellipse cx="0" cy="-6" rx="19" ry="18" fill="#0b0b0c" />
      {[-17, -10, -3, 4].map((y) => (
        <rect
          key={y}
          x={-Math.sqrt(Math.max(0, 361 - (y + 6) ** 2 * 1.11))}
          y={y}
          width={2 * Math.sqrt(Math.max(0, 361 - (y + 6) ** 2 * 1.11))}
          height="3"
          rx="1.2"
          fill={f('steel')}
        />
      ))}
      <ellipse cx="0" cy="-6" rx="19.5" ry="18.5" fill="none" stroke={f('steel')} strokeWidth="2.4" />
      <circle cx="0" cy="28" r="3.4" fill="#111214" stroke="rgba(255,255,255,0.4)" strokeWidth="0.7" />
    </>
  );
}

// A measurement mic: a thin wand with a tiny capsule at its tip.
function wand(f: Fill) {
  return (
    <>
      <rect x="-3" y="-22" width="6" height="66" rx="2" fill={f('steel')} />
      <rect x="-3" y="-22" width="6" height="9" rx="2" fill="#0c0c0d" />
      <rect x="-3" y="-22" width="6" height="9" rx="2" fill={f('mesh')} />
      <path d="M-3 40 L3 40 L8 58 L8 104 L-8 104 L-8 58 Z" fill={f('charcoal')} />
      <rect x="-8" y="64" width="16" height="1.2" fill="rgba(255,255,255,0.25)" />
      <rect x="-8" y="84" width="16" height="1.2" fill="rgba(0,0,0,0.6)" />
    </>
  );
}

// Every mic drawing: its body, the body's width where the clip holds it, and
// where the body ends and the connector begins.
export const micBodies = {
  dynamic: { body: dynamic, clipWidth: 20, tail: 100 },
  broad: { body: broad, clipWidth: 34, tail: 96 },
  condenser: { body: condenser, clipWidth: 38, tail: 104 },
  ribbon: { body: (f: Fill) => ribbon(f, 'steel', 'slotsH'), clipWidth: 14, tail: 100 },
  vintage: { body: (f: Fill) => ribbon(f, 'brass', 'slotsV'), clipWidth: 14, tail: 100 },
  pencil: { body: pencil, clipWidth: 16, tail: 108 },
  side: { body: side, clipWidth: 22, tail: 96 },
  kick: { body: kick, clipWidth: 20, tail: 100 },
  broadcast: { body: broadcast, clipWidth: 30, tail: 98 },
  warm: { body: warm, clipWidth: 40, tail: 104 },
  tube: { body: tube, clipWidth: 36, tail: 104 },
  activeRibbon: { body: activeRibbon, clipWidth: 26, tail: 96 },
  bullet: { body: bullet, clipWidth: 16, tail: 98 },
  wand: { body: wand, clipWidth: 16, tail: 104 },
} satisfies Record<string, { body: (f: Fill) => ReactElement; clipWidth: number; tail: number }>;

export type MicLook = keyof typeof micBodies;
