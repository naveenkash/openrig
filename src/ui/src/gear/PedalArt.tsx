// The paintwork on a pedal's face: one line drawing per effect, printed in
// the pedal's ink behind the footswitch. All of it is OpenRig's own.
import type { ReactNode } from 'react';

const wave = (y: number) => `M4 ${y} q16.5 -15 33 0 t33 0 t33 0 t33 0`;

const coreMotifs: Record<string, ReactNode> = {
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

const driveMotifs: Record<string, ReactNode> = {
  // Boosts: an arrow up, plain for the clean one, over a sun's rays for the bright one.
  'boost.clean': <path d="M70 12 L108 52 H86 V98 H54 V52 H32 Z" />,
  'boost.treble': (
    <>
      <path d="M36 92 a34 34 0 0 1 68 0 Z" fill="currentColor" stroke="none" />
      {[-72, -36, 0, 36, 72].map((a) => (
        <path key={a} d="M70 44 V18" transform={`rotate(${a} 70 92)`} />
      ))}
    </>
  ),
  // Drives: a wave rounded off, a pile of cabinets, a flame.
  'drive.open': (
    <>
      <path d="M4 55 C22 6 48 6 66 55 S112 104 136 55" />
      <path d="M4 55 C24 26 46 26 66 55 S114 84 136 55" opacity="0.45" />
    </>
  ),
  'drive.stack': [0, 1, 2].map((i) => (
    <g key={i} opacity={1 - i * 0.22}>
      <rect x="34" y={76 - i * 33} width="72" height="28" rx="4" />
      <circle cx="56" cy={90 - i * 33} r="8" />
      <circle cx="84" cy={90 - i * 33} r="8" />
    </g>
  )),
  'drive.gold': <path d="M70 102 C38 102 30 74 48 54 C52 66 58 66 60 58 C56 38 66 20 82 8 C80 30 108 44 106 74 C104 92 90 102 70 102 Z" />,
  // Distortions: tops cut off, teeth, horns, a tight grid, a bass clef's curl.
  'dist.classic': <path d="M4 84 L20 28 H48 L64 84 H92 L108 28 H136" strokeWidth="6" />,
  'dist.grit': <path d="M4 40 L22 92 L38 34 L54 98 L72 26 L88 92 L104 38 L120 88 L136 46" strokeWidth="5" />,
  'dist.scoop': <path d="M10 14 C10 74 40 98 70 98 S130 74 130 14 C118 48 98 62 70 62 S22 48 10 14 Z" fill="currentColor" stroke="none" />,
  'dist.tight': [0, 1, 2, 3, 4, 5].map((i) => <path key={i} d={`M${16 + i * 21} ${i % 2 ? 26 : 12} V${i % 2 ? 84 : 98}`} strokeWidth="8" />),
  'dist.bass': (
    <>
      <path d="M40 52 a14 14 0 1 1 14 14 M40 52 C40 14 100 10 100 48 C100 78 72 94 40 102" strokeWidth="6" />
      <circle cx="118" cy="34" r="4" fill="currentColor" />
      <circle cx="118" cy="60" r="4" fill="currentColor" />
    </>
  ),
  // Fuzzes: a flower, bricks, a torn edge, one ring above another.
  'fuzz.round': (
    <>
      {[0, 60, 120, 180, 240, 300].map((a) => (
        <ellipse key={a} cx="70" cy="28" rx="13" ry="20" transform={`rotate(${a} 70 56)`} />
      ))}
      <circle cx="70" cy="56" r="9" fill="currentColor" />
    </>
  ),
  'fuzz.wall': [0, 1, 2, 3].map((row) => (
    <g key={row}>
      {[0, 1, 2, 3].map((i) => (
        <rect key={i} x={(row % 2 ? -14 : 4) + i * 36} y={10 + row * 24} width="31" height="19" rx="2" />
      ))}
    </g>
  )),
  'fuzz.torn': (
    <>
      <path d="M4 30 L26 44 L38 24 L58 50 L74 28 L92 52 L108 30 L136 46" />
      <path d="M4 66 L26 80 L38 60 L58 86 L74 64 L92 88 L108 66 L136 82" opacity="0.6" />
    </>
  ),
  'fuzz.octave': (
    <>
      <circle cx="70" cy="74" r="28" />
      <circle cx="70" cy="28" r="14" fill="currentColor" />
    </>
  ),
};

const voiceMotifs: Record<string, ReactNode> = {
  // A guitar's sound hole and strings.
  acoustic: (
    <>
      <circle cx="70" cy="55" r="40" />
      <circle cx="70" cy="55" r="33" strokeWidth="1.5" />
      {[-15, -9, -3, 3, 9, 15].map((x) => (
        <path key={x} d={`M${70 + x} 2 V108`} strokeWidth="1.6" />
      ))}
    </>
  ),
  // A filter's peak, opening.
  envfilter: [0, 1, 2].map((i) => (
    <path
      key={i}
      d={`M4 74 H${28 + i * 24} C${40 + i * 24} 74 ${42 + i * 24} 16 ${50 + i * 24} 16 S${62 + i * 24} 98 ${78 + i * 24} 98`}
      opacity={0.4 + i * 0.3}
    />
  )),
  // A trail across the sky.
  flanger: (
    <>
      <path d="M4 96 C54 92 96 66 132 16" />
      <path d="M4 78 C48 76 90 54 122 12" opacity="0.65" />
      <path d="M4 60 C42 58 80 42 110 10" opacity="0.35" />
    </>
  ),
  // Buckets passed down a line.
  'chorus.analog': [0, 1, 2, 3].map((i) => <path key={i} d={`M${8 + i * 33} ${30 + (i % 2) * 22} h26 l-5 36 h-16 Z`} opacity={1 - i * 0.18} />),
  vibrato: <path d="M4 55 q8 -44 16 0 t16 0 t16 0 t17 0 t17 0 t17 0 t17 0 t16 0" />,
  // Two waves crossing.
  phaser: (
    <>
      <path d="M4 55 C28 0 44 0 70 55 S112 110 136 55" />
      <path d="M4 55 C28 110 44 110 70 55 S112 0 136 55" opacity="0.55" />
    </>
  ),
  // A planet with its ring.
  vibe: (
    <>
      <circle cx="70" cy="55" r="22" fill="currentColor" stroke="none" />
      <ellipse cx="70" cy="55" rx="60" ry="17" transform="rotate(-20 70 55)" />
    </>
  ),
  // Loud, quiet, loud.
  tremolo: [14, 34, 50, 34, 14, 34, 50, 34, 14].map((h, i) => <path key={i} d={`M${10 + i * 15} ${55 - h} V${55 + h}`} strokeWidth="6" />),
  // One note, and two beneath it.
  octaver: [0, 1, 2].map((i) => <circle key={i} cx="70" cy={20 + i * 14 + i * i * 6} r={10 + i * 8} opacity={1 - i * 0.25} />),
  // Three notes on a stave, moving together.
  harmony: (
    <>
      {[22, 38, 54, 70, 86].map((y) => (
        <path key={y} d={`M4 ${y} H136`} strokeWidth="1.4" opacity="0.6" />
      ))}
      {[0, 1, 2].map((i) =>
        [0, 24].map((dy) => <ellipse key={`${i}${dy}`} cx={32 + i * 38} cy={62 - i * 12 + dy} rx="9" ry="7" fill="currentColor" stroke="none" />),
      )}
    </>
  ),
  // Repeats sinking, a pair of reels, an oily swirl.
  'echo.analog': [0, 1, 2, 3, 4].map((i) => <path key={i} d={`M${14 + i * 28} ${18 + i * 14} V98`} strokeWidth="9" opacity={1 - i * 0.18} />),
  'echo.reel': (
    <>
      {[36, 104].map((x) => (
        <g key={x}>
          <circle cx={x} cy="42" r="28" />
          <circle cx={x} cy="42" r="7" fill="currentColor" />
          {[0, 120, 240].map((a) => (
            <circle key={a} cx={x} cy="25" r="5" transform={`rotate(${a} ${x} 42)`} />
          ))}
        </g>
      ))}
      <path d="M8 46 C10 92 40 98 70 98 S130 92 132 46" />
    </>
  ),
  'echo.oil': <path d="M70 55 C70 45 86 45 86 58 C86 76 54 78 52 56 C50 30 102 26 106 58 C110 96 34 100 30 56 C28 16 112 2 128 50" />,
  // A coil.
  spring: (
    <path d="M4 55 h10 c0 -40 24 -40 24 0 s-16 34 -16 0 c0 -40 32 -40 32 0 s-16 34 -16 0 c0 -40 32 -40 32 0 s-16 34 -16 0 c0 -40 32 -40 32 0 s-16 34 -16 0 c0 -40 32 -40 32 0 h18" />
  ),
  // From nothing to loud.
  swell: <path d="M6 58 C60 56 96 44 134 12 V100 C96 70 60 60 6 58 Z" fill="currentColor" stroke="none" />,
};

const motifs: Record<string, ReactNode> = { ...coreMotifs, ...driveMotifs, ...voiceMotifs };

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
