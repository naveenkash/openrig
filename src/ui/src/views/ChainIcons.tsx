// The chain strip's own icons.
import type { ChainType } from '../bridge/types';

// A tuning fork, ringing.
export function TunerIcon() {
  return (
    <svg viewBox="0 0 28 28" width="28" height="28" aria-hidden="true">
      <g fill="none" stroke="currentColor" strokeLinecap="round">
        <path d="M11 6v7a3 3 0 0 0 6 0V6M14 16v7" strokeWidth="2" />
        <path d="M7.4 7.5a7 7 0 0 0 0 7M20.6 7.5a7 7 0 0 1 0 7" strokeWidth="1.5" />
        <path d="M4.3 5.8a11 11 0 0 0 0 10.4M23.7 5.8a11 11 0 0 1 0 10.4" strokeWidth="1.3" opacity="0.6" />
      </g>
    </svg>
  );
}

export function MixerIcon() {
  return (
    <svg viewBox="0 0 28 28" width="28" height="28" aria-hidden="true">
      <path d="M8 5v18M14 5v18M20 5v18" fill="none" stroke="currentColor" strokeWidth="1.5" strokeLinecap="round" opacity="0.6" />
      <rect x="5.2" y="14" width="5.6" height="3.6" rx="1" fill="currentColor" />
      <rect x="11.2" y="8" width="5.6" height="3.6" rx="1" fill="currentColor" />
      <rect x="17.2" y="16.5" width="5.6" height="3.6" rx="1" fill="currentColor" />
    </svg>
  );
}

// A section with nothing in it: the signal goes straight through.
export function ThroughIcon() {
  return (
    <svg viewBox="0 0 28 28" width="26" height="26" aria-hidden="true">
      <path d="M6 14h16M18.6 10.8 22 14l-3.4 3.2" fill="none" stroke="currentColor" strokeWidth="1.7" strokeLinecap="round" strokeLinejoin="round" />
    </svg>
  );
}

// One line becoming two.
export function SplitIcon() {
  return (
    <svg viewBox="0 0 28 28" width="28" height="28" aria-hidden="true">
      <g fill="none" stroke="currentColor" strokeWidth="1.6" strokeLinecap="round" strokeLinejoin="round">
        <path d="M4 14h5M9 14c3 0 2-5 5-5h7M9 14c3 0 2 5 5 5h7" />
        <path d="M18.8 6.6 21.4 9l-2.6 2.4M18.8 16.6 21.4 19l-2.6 2.4" />
      </g>
    </svg>
  );
}

// The four layouts, as arrows: one path, one that forks in two or in three, two side by side.
export function ChainTypeIcon({ type }: { type: ChainType }) {
  const head = (x: number, y: number) => `M${x - 3} ${y - 3}L${x} ${y}L${x - 3} ${y + 3}`;
  const paths: Record<ChainType, string> = {
    single: `M4 14h20${head(24, 14)}`,
    split2: `M4 14h5M9 14c3.5 0 2.5-5 6-5h9M9 14c3.5 0 2.5 5 6 5h9${head(24, 9)}${head(24, 19)}`,
    split3: `M4 14h20M8 14c3.5 0 2.5-7 6-7h10M8 14c3.5 0 2.5 7 6 7h10${head(24, 7)}${head(24, 14)}${head(24, 21)}`,
    parallel: `M4 9.5h20M4 18.5h20${head(24, 9.5)}${head(24, 18.5)}`,
  };
  return (
    <svg viewBox="0 0 28 28" width="28" height="28" aria-hidden="true">
      <path d={paths[type]} fill="none" stroke="currentColor" strokeWidth="1.7" strokeLinecap="round" strokeLinejoin="round" />
    </svg>
  );
}
