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

// Every mic drawing: its body, the body's width where the clip holds it, and
// where the body ends and the connector begins.
export const micBodies = {
  dynamic: { body: dynamic, clipWidth: 20, tail: 100 },
  broad: { body: broad, clipWidth: 34, tail: 96 },
  condenser: { body: condenser, clipWidth: 38, tail: 104 },
  ribbon: { body: (f: Fill) => ribbon(f, 'steel', 'slotsH'), clipWidth: 14, tail: 100 },
  vintage: { body: (f: Fill) => ribbon(f, 'brass', 'slotsV'), clipWidth: 14, tail: 100 },
  pencil: { body: pencil, clipWidth: 16, tail: 108 },
} satisfies Record<string, { body: (f: Fill) => ReactElement; clipWidth: number; tail: number }>;

export type MicLook = keyof typeof micBodies;
