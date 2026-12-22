// The paintwork on a pedal's face: one line drawing per effect, printed in
// the pedal's ink behind the footswitch. All of it is OpenRig's own.
import type { ReactNode } from 'react';

const wave = (y: number) => `M4 ${y} q16.5 -15 33 0 t33 0 t33 0 t33 0`;

const motifs: Record<string, ReactNode> = {
  // A bolt, for something that hits the amp harder.
  overdrive: <path d="M82 6 L44 58 H68 L54 104 L98 46 H74 Z" fill="currentColor" stroke="none" />,
  // Three voices drifting against each other.
  chorus: (
    <>
      <path d={wave(34)} />
      <path d={wave(55)} opacity="0.7" />
      <path d={wave(76)} opacity="0.4" />
    </>
  ),
  // A note and its repeats, each one fainter.
  delay: [0, 1, 2, 3].map((i) => <circle key={i} cx={24 + i * 31} cy={55} r={20 - i * 3.5} opacity={1 - i * 0.24} />),
  // Loud and quiet squeezed toward the middle.
  compressor: (
    <>
      <path d="M70 12 V98" />
      <path d="M8 55 H54 M40 41 L56 55 L40 69" />
      <path d="M132 55 H86 M100 41 L84 55 L100 69" />
    </>
  ),
  // A signal, and the line it has to clear.
  gate: (
    <>
      {[30, 62, 44, 88, 52, 20, 70, 36].map((h, i) => (
        <path key={i} d={`M${14 + i * 16} 100 V${100 - h}`} strokeWidth="7" opacity={h > 40 ? 1 : 0.35} />
      ))}
      <path d="M4 60 H136" strokeDasharray="5 5" strokeWidth="2" />
    </>
  ),
  // A tone curve: a lift in the lows, a cut, a lift in the highs.
  eq5: (
    <>
      <path d="M4 55 H136" strokeWidth="1.5" opacity="0.5" />
      <path d="M4 62 C20 62 22 28 38 28 S56 82 72 82 S92 34 108 34 S124 50 136 50" />
    </>
  ),
  // Sound spreading out from a point.
  reverb: [0, 1, 2, 3].map((i) => (
    <path key={i} d={`M${70 - (16 + i * 17)} 98 a${16 + i * 17} ${16 + i * 17} 0 0 1 ${2 * (16 + i * 17)} 0`} opacity={1 - i * 0.22} />
  )),
};

export function PedalMotif({ type }: { type: string }) {
  const art = motifs[type];
  if (!art) return null;
  return (
    <svg
      className="pedal__motif"
      viewBox="0 0 140 110"
      fill="none"
      stroke="currentColor"
      strokeWidth="4"
      strokeLinecap="round"
      strokeLinejoin="round"
      aria-hidden="true"
    >
      {art}
    </svg>
  );
}
