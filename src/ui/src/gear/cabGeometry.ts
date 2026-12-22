// Cab room geometry for the UI: how much each cone bleeds into a mic. The
// same formula as dsp::coneGains (src/dsp/CabSynth.cpp); keep them in step.

export interface CabGeometry {
  // Cone centres on the baffle, in inches (x right, y up).
  centres: [number, number][];
  // A mic offset of 1 (10 on the knob) reaches this far from a cone's centre.
  radius: number;
}

export function geometryOf(status: Record<string, unknown> | undefined): CabGeometry | null {
  const centres = status?.coneCentres;
  const radius = Number(status?.coneRadius);
  if (!Array.isArray(centres) || !centres.length || !(radius > 0)) return null;
  return { centres: centres as [number, number][], radius };
}

const clamp = (v: number, lo: number, hi: number) => Math.min(hi, Math.max(lo, v));

// The distance knob (0..1) in metres from the grille.
export const distanceMetres = (distance: number) => 0.01 + 0.47 * clamp(distance, 0, 1);

const cardioid = (lateral: number, depth: number) => 0.5 + 0.5 * Math.cos(Math.atan2(lateral, depth));

// Each cone's level in a mic aimed at `cone`, relative to that cone (1).
// x and y are in cone radii (-1..1), distance 0..1.
export function coneGains(g: CabGeometry, cone: number, x: number, y: number, distance: number): number[] {
  const own = clamp(Math.round(cone), 0, g.centres.length - 1);
  const [cx, cy] = g.centres[own]!;
  const mx = cx + clamp(x, -1, 1) * g.radius;
  const my = cy + clamp(y, -1, 1) * g.radius;
  const depth = distanceMetres(distance);
  const lateral = g.centres.map(([px, py]) => Math.hypot(mx - px, my - py) * 0.0254);
  const d0 = Math.hypot(lateral[own]!, depth);
  const c0 = cardioid(lateral[own]!, depth);
  return lateral.map((l, j) => (j === own ? 1 : (d0 / Math.hypot(l, depth)) * (cardioid(l, depth) / c0)));
}
