// How far off the note is, as the tuner prints it: signed, to a tenth of a
// cent. The sign is chosen from the printed figure, so an offset too small
// to show reads ±0.0 like zero itself, not +0.0 or −0.0.
export function centsFigure(cents: number): string {
  const figure = Math.abs(cents).toFixed(1);
  const sign = figure === '0.0' ? '±' : cents > 0 ? '+' : '−';
  return `${sign}${figure}`;
}
