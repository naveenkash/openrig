// Procedural material textures, drawn once at start-up into canvases and
// exposed as CSS custom properties (--tex-*). Everything is generated, so
// the UI ships no image files and no third-party artwork. All textures
// tile seamlessly.

type Rgb = [number, number, number];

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

// Fine neutral grain (powder coat, painted panels), as a light/dark overlay.
function grain(): string {
  const r = rng(7);
  return paint(128, 128, () => {
    const v = r();
    return v > 0.5 ? [255, 255, 255, Math.round((v - 0.5) * 70)] : [0, 0, 0, Math.round((0.5 - v) * 90)];
  });
}

// Leather-like tolex: a bumpy height field lit from the top left.
function tolex(): string {
  const size = 256;
  const height = fbm(size, 32, 3, 11, 0.55);
  const pebble = noiseField(size, 96, 19);
  const h = (x: number, y: number) => height(x, y) * 0.6 + pebble(x, y) * 0.4;
  return paint(size, size, (x, y) => {
    const dx = h(x + 1, y) - h(x - 1, y),
      dy = h(x, y + 1) - h(x, y - 1);
    const light = 0.5 - (dx * 0.7 + dy * 0.7) * 5.5; // light from up-left
    const cavity = (h(x, y) - 0.5) * 0.6;
    const v = clamp(128 + (light - 0.5) * 70 + cavity * 40);
    return [v, v, v, 255];
  });
}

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

// Woven grille cloth: alternating warp and weft with slub noise.
function grille(): string {
  const size = 64;
  const slub = fbm(size, 8, 2, 31);
  return paint(size, size, (x, y) => {
    const cell = 4;
    const cx = x % cell,
      cy = y % cell;
    const over = (Math.floor(x / cell) + Math.floor(y / cell)) % 2 === 0;
    const thread = over ? Math.sin((cy / cell) * Math.PI) : Math.sin((cx / cell) * Math.PI);
    const v = clamp(70 + thread * 120 + (slub(x, y) - 0.5) * 60);
    return [v, v, v, 255];
  });
}

// Floor boards: planks with grain lines, knots and seams, warm brown.
function wood(): string {
  const w = 512,
    h = 512;
  const plankH = 64;
  const grainNoise = fbm(w, 4, 3, 41);
  const fine = noiseField(w, 128, 43);
  const r = rng(47);
  const plankTone = Array.from({ length: h / plankH }, () => 0.8 + r() * 0.35);
  const offsets = Array.from({ length: h / plankH }, () => Math.floor(r() * w));
  const base: Rgb = [92, 60, 38];
  return paint(w, h, (x, y) => {
    const plank = Math.floor(y / plankH);
    const local = y % plankH;
    const xx = (x + offsets[plank]!) % w;
    const g = Math.sin((local + grainNoise(xx, y) * 70) * 0.55 + xx * 0.004) * 0.5 + 0.5;
    const seam = local < 1 ? 0.35 : local > plankH - 2 ? 0.6 : 1;
    const endSeam = xx % 256 < 1 ? 0.5 : 1;
    const k = plankTone[plank]! * (0.78 + g * 0.3 + (fine(x, y) - 0.5) * 0.12) * seam * endSeam;
    return [clamp(base[0] * k), clamp(base[1] * k), clamp(base[2] * k), 255];
  });
}

// Studio wall: dark fabric-covered panels with soft seams.
function wall(): string {
  const w = 256,
    h = 256;
  const weave = fbm(w, 64, 2, 53);
  const blotch = fbm(w, 4, 3, 59);
  return paint(w, h, (x, y) => {
    const seam = x % 128 < 2 ? 0.55 : 1;
    const v = (34 + (weave(x, y) - 0.5) * 18 + (blotch(x, y) - 0.5) * 14) * seam;
    return [clamp(v * 0.95), clamp(v * 0.93), clamp(v), 255];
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

// Wear: a few fine scratches and soft smudges, as a see-through overlay for
// gear that has been carried about.
function scuffs(): string {
  const size = 512;
  const canvas = document.createElement('canvas');
  canvas.width = size;
  canvas.height = size;
  const ctx = canvas.getContext('2d')!;
  const r = rng(89);
  for (let i = 0; i < 14; i++) {
    const x = r() * size,
      y = r() * size,
      radius = 30 + r() * 90;
    const g = ctx.createRadialGradient(x, y, 0, x, y, radius);
    g.addColorStop(0, `rgba(0,0,0,${0.05 + r() * 0.09})`);
    g.addColorStop(1, 'rgba(0,0,0,0)');
    ctx.fillStyle = g;
    ctx.fillRect(x - radius, y - radius, radius * 2, radius * 2);
  }
  ctx.lineCap = 'round';
  for (let i = 0; i < 90; i++) {
    const x = r() * size,
      y = r() * size;
    const angle = r() < 0.7 ? (r() - 0.5) * 0.5 : r() * Math.PI;
    const length = 6 + r() * r() * 120;
    ctx.strokeStyle = `rgba(255,255,255,${0.025 + r() * 0.075})`;
    ctx.lineWidth = 0.4 + r() * 0.8;
    ctx.beginPath();
    ctx.moveTo(x, y);
    ctx.lineTo(x + Math.cos(angle) * length, y + Math.sin(angle) * length);
    ctx.stroke();
  }
  return canvas.toDataURL('image/png');
}

let installed = false;

export function installTextures(root: HTMLElement = document.documentElement) {
  if (installed || typeof document === 'undefined') return;
  installed = true;
  const set = (name: string, url: string) => root.style.setProperty(`--tex-${name}`, `url("${url}")`);
  set('grain', grain());
  set('tolex', tolex());
  set('brushed', brushed());
  set('grille', grille());
  set('wood', wood());
  set('wall', wall());
  set('powder', powder());
  set('perforated', perforated());
  set('scuffs', scuffs());
  set('carbon', carbon());
}
