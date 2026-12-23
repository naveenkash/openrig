// The pictures of the gear (public/art), rendered by tools/gearart: how far
// each reaches past the piece it shows, and where they are served from.
export const artUrl = (name: string) => `art/${name}.webp`;

export type ArtShape = 'amp' | 'cab' | 'pedal' | 'rocker' | 'rack';

// Past the left, top, right and bottom edge, in interface pixels: room for a
// box's top or front wall, its corners and its handle.
export const overhang: Record<ArtShape, [number, number, number, number]> = {
  amp: [12, 34, 12, 26],
  cab: [12, 26, 12, 40],
  pedal: [6, 6, 6, 18],
  rocker: [0, 6, 0, 18],
  rack: [0, 0, 0, 0],
};

// A knob's picture holds each of its positions, from fully left to fully right, in rows.
export const KNOB_POSITIONS = 101;
export const KNOB_COLUMNS = 11;

// Where in its picture a knob turned to `norm` (0 to 1) is, as a CSS background position.
export function knobPosition(norm: number): string {
  const frame = Math.round(Math.min(1, Math.max(0, norm)) * (KNOB_POSITIONS - 1));
  const rows = Math.ceil(KNOB_POSITIONS / KNOB_COLUMNS);
  const percent = (i: number, count: number) => `${(100 * i) / (count - 1)}%`;
  return `${percent(frame % KNOB_COLUMNS, KNOB_COLUMNS)} ${percent(Math.floor(frame / KNOB_COLUMNS), rows)}`;
}
