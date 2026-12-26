// A curve of dB values as an SVG path, `range` dB either side of the middle.
export function curvePath(values: number[], width: number, height: number, range: number): string {
  return values
    .map((db, i) => {
      const x = (i / (values.length - 1)) * width;
      const y = height / 2 - (Math.max(-range, Math.min(range, db)) / range) * (height / 2);
      return `${i === 0 ? 'M' : 'L'}${x.toFixed(1)} ${y.toFixed(1)}`;
    })
    .join('');
}
