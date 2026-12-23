// Procedural material textures, drawn once at start-up into canvases and
// exposed as CSS custom properties (--tex-*). They cover what is
// not a rendered picture (components/GearArt.tsx). All tile seamlessly.

// Seeded PRNG (mulberry32), so textures look the same on every launch.
function rng(seed: number) {
  let a = seed >>> 0;
  return () => {
    a = (a + 0x6d2b79f5) >>> 0;
    let t = a;
    t = Math.imul(t ^ (t >>> 15), t | 1);
    t ^= t + Math.imul(t ^ (t >>> 7), t | 61);
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}

// Tileable value noise with smooth interpolation; fbm sums octaves.
function noiseField(size: number, cells: number, seed: number): (x: number, y: number) => number {
  const r = rng(seed);
  const lattice = new Float32Array(cells * cells).map(() => r());
  const at = (i: number, j: number) => lattice[(((j % cells) + cells) % cells) * cells + (((i % cells) + cells) % cells)]!;
  const fade = (t: number) => t * t * (3 - 2 * t);
  return (x, y) => {
    const fx = (x / size) * cells,
      fy = (y / size) * cells;
    const i = Math.floor(fx),
      j = Math.floor(fy);
    const u = fade(fx - i),
      v = fade(fy - j);
    const a = at(i, j) + (at(i + 1, j) - at(i, j)) * u;
    const b = at(i, j + 1) + (at(i + 1, j + 1) - at(i, j + 1)) * u;
    return a + (b - a) * v;
  };
}

function fbm(size: number, baseCells: number, octaves: number, seed: number, gain = 0.5) {
  const layers = Array.from({ length: octaves }, (_, o) => noiseField(size, baseCells << o, seed + o * 101));
  return (x: number, y: number) => {
    let sum = 0,
      amp = 1,
      norm = 0;
    for (const layer of layers) {
      sum += layer(x, y) * amp;
      norm += amp;
      amp *= gain;
    }
    return sum / norm;
  };
}

function paint(w: number, h: number, pixel: (x: number, y: number) => [number, number, number, number]): string {
  const canvas = document.createElement('canvas');
  canvas.width = w;
  canvas.height = h;
  const ctx = canvas.getContext('2d')!;
  const img = ctx.createImageData(w, h);
  for (let y = 0; y < h; y++)
    for (let x = 0; x < w; x++) {
      const [r, g, b, a] = pixel(x, y);
      const k = (y * w + x) * 4;
      img.data[k] = r;
      img.data[k + 1] = g;
      img.data[k + 2] = b;
      img.data[k + 3] = a;
    }
  ctx.putImageData(img, 0, 0);
  return canvas.toDataURL('image/png');
}

const clamp = (v: number) => Math.max(0, Math.min(255, Math.round(v)));

// Brushed metal: long horizontal streaks.
function brushed(): string {
  const w = 512,
    h = 128;
  const r = rng(23);
  const rows = Array.from({ length: h }, () => r());
  const streak = noiseField(w, 6, 29);
  return paint(w, h, (x, y) => {
    const v = clamp(128 + (rows[y]! - 0.5) * 70 + (streak(x, y) - 0.5) * 40 + (r() - 0.5) * 16);
    return [v, v, v, 255];
  });
}

// Wrinkle-finish powder coat: a fine bumpy surface lit from the top left,
// as a neutral overlay for painted steel.
function powder(): string {
  const size = 192;
  const fine = noiseField(size, 96, 71);
  const mid = noiseField(size, 48, 73);
  const cloud = fbm(size, 6, 2, 79);
  const h = (x: number, y: number) => fine(x, y) * 0.55 + mid(x, y) * 0.45;
  return paint(size, size, (x, y) => {
    const dx = h(x + 1, y) - h(x - 1, y),
      dy = h(x, y + 1) - h(x, y - 1);
    const v = clamp(128 - (dx + dy) * 150 + (cloud(x, y) - 0.5) * 26);
    return [v, v, v, 255];
  });
}

// Perforated steel: staggered round holes punched through a dark sheet.
// Each hole shows the far wall of the sheet's thickness catching the light,
// and a rolled edge that is bright toward the light and dark away from it.
// Drawn at four times its shown size so the holes stay round.
function perforated(): string {
  const tile = 80;
  const radius = 14.5,
    wall = 4.5;
  const speck = rng(83);
  const centres: [number, number][] = [
    [20, 20],
    [60, 60],
  ];
  return paint(tile, tile, (x, y) => {
    let best = 1e9,
      bx = 0,
      by = 0;
    for (const [cx, cy] of centres)
      for (const ox of [-tile, 0, tile])
        for (const oy of [-tile, 0, tile]) {
          const dx = x + 0.5 - cx - ox,
            dy = y + 0.5 - cy - oy;
          const d = Math.hypot(dx, dy);
          if (d < best) {
            best = d;
            bx = dx;
            by = dy;
          }
        }
    // +1 toward the lower right (away from the light), -1 toward the upper left.
    const away = best > 0 ? (bx + by) / (best * Math.SQRT2) : 0;
    let v: number;
    if (best < radius - wall) v = 3;
    else if (best < radius) v = 12 + Math.max(0, away) * 62;
    else if (best < radius + 2.6) v = 50 - away * 36;
    else v = 43 + (speck() - 0.5) * 7;
    return [clamp(v), clamp(v), clamp(v * 1.05), 255];
  });
}

// Carbon-fibre cloth under lacquer: a 2/2 twill of flat tows, each one
// brightest along its middle where it rides over the one beneath and dark
// where it dives under. Drawn large; shown small.
function carbon(): string {
  const cell = 8; // one tow's width
  const size = cell * 4;
  const speck = rng(97);
  return paint(size, size, (x, y) => {
    const cx = Math.floor(x / cell),
      cy = Math.floor(y / cell);
    // In a 2/2 twill the warp is on top for two cells, then the weft for two, stepping one cell each row.
    const warp = (((cx - cy) % 4) + 4) % 4 < 2;
    // How far along its two-cell float this point is, 0 at the ends and 1 in the middle.
    const along = warp ? (((y - cx * cell) % (cell * 2)) + cell * 2) % (cell * 2) : (((x + cy * cell + cell) % (cell * 2)) + cell * 2) % (cell * 2);
    const rise = Math.sin((along / (cell * 2)) * Math.PI);
    // Across the tow: darker at its edges, where the next one begins.
    const across = (warp ? x : y) % cell;
    const edge = Math.min(across, cell - 1 - across) === 0 ? 0.55 : 1;
    const v = (warp ? 17 : 13) + rise * rise * (warp ? 30 : 22) * edge + (speck() - 0.5) * 4;
    return [clamp(v), clamp(v), clamp(v * 1.04), 255];
  });
}

let installed = false;

export function installTextures(root: HTMLElement = document.documentElement) {
  if (installed || typeof document === 'undefined') return;
  installed = true;
  const set = (name: string, url: string) => root.style.setProperty(`--tex-${name}`, `url("${url}")`);
  set('brushed', brushed());
  set('powder', powder());
  set('perforated', perforated());
  set('carbon', carbon());
}
