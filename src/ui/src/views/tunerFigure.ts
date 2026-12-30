// How far off the note is, as the tuner prints it: signed, to a tenth of a cent.
export function centsFigure(cents: number): string {
  return `${cents > 0 ? '+' : cents < 0 ? '−' : '±'}${Math.abs(cents).toFixed(1)}`;
}
