// The guitar cable: a soft hose with light running through it. It is drawn only
// where the screen is, from the knots the ride has measured: gear it plugs
// into, or places it has to pass to stay out of the way of the words.
import { INK, live, type PartName } from './live';
import { clamp, smooth } from './math';
import type { Panel, Stage } from './ride';

interface Tone {
  rgb: number[];
  uneven: number;
  rough: number;
  echo: number;
  level: number;
}
interface Point {
  X: number;
  Y: number;
  tone: Tone;
  reach: number;
  v: number;
  nx: number;
  ny: number;
}
const CLEAN: Tone = { rgb: [255, 243, 220], uneven: 1, rough: 0, echo: 0, level: 1 };
// What each piece of gear does to the light that comes out of it.
const DOES: Record<PartName, Partial<Tone>> = {
  Compressor: { rgb: [255, 226, 150], uneven: 0.15 },
  Overdrive: { rgb: [255, 176, 40], rough: 0.6 },
  Amberline: { rgb: [255, 104, 62], rough: 1 },
  Delay: { rgb: [150, 226, 212], echo: 1, rough: 0.6 },
};
const mixTone = (a: Tone, change: Partial<Tone>, m: number): Tone => {
  const b = { ...a, ...change },
    mix = (k: 'uneven' | 'rough' | 'echo' | 'level') => a[k] + (b[k] - a[k]) * m;
  return { rgb: a.rgb.map((v, n) => v + (b.rgb[n] - v) * m), uneven: mix('uneven'), rough: mix('rough'), echo: mix('echo'), level: mix('level') };
};
const swell = (s: number, t: number, tone: Tone) => {
  const run = s / 118 - t * 1.2;
  const hump = (r: number) => Math.max(0, Math.cos(r * Math.PI)) ** 2.4 * (1 - tone.uneven * (0.5 + 0.5 * Math.sin(Math.round(r / 2) * 2.4)) * 0.8);
  return hump(run) + tone.echo * 0.5 * hump(run + 0.62) + tone.rough * 0.16 * Math.sin(s / 9 - t * 13) * Math.sin(s / 31 - t * 5);
};

export function makeCable(lead: HTMLCanvasElement, stage: Stage) {
  const leadPen = lead.getContext('2d')!,
    partGlow = { ...live.parts };
  let sway = 0,
    swayFrom: number | null = null,
    loud = 0;
  return (now: number, dt: number) => {
    const { W, along, panels, knots, gearAt } = stage;
    const tall = lead.clientHeight,
      top = stage.pin.clientHeight - tall,
      dpr = Math.min(2, devicePixelRatio || 1),
      t = now / 1000,
      p = leadPen;
    if (!W || !tall) return;
    if (lead.width !== Math.round(W * dpr) || lead.height !== Math.round(tall * dpr)) {
      lead.width = Math.round(W * dpr);
      lead.height = Math.round(tall * dpr);
    }
    p.setTransform(dpr, 0, 0, dpr, 0, -top * dpr);
    p.clearRect(0, top, W, tall);
    const f = dt / 16.7,
      part = 1 - Math.exp(-dt / 160);
    // Moving along drags the slack behind it, and it settles back.
    swayFrom ??= along;
    sway += (clamp((along - swayFrom) * 1100, -34, 34) / Math.max(0.5, f) - sway) * (1 - Math.exp(-dt / 220));
    swayFrom = along;
    stage.hand.x += (stage.hand.tx - stage.hand.x) * part;
    stage.hand.y += (stage.hand.ty - stage.hand.y) * part;
    loud += ((live.playing ? Math.min(1, live.push * 7) : 0) - loud) * part;
    const tones: Tone[] = [CLEAN];
    (Object.keys(DOES) as PartName[]).forEach((k) => {
      partGlow[k] += (live.parts[k] - partGlow[k]) * part;
      let next = mixTone(tones.at(-1)!, DOES[k], partGlow[k]);
      if (k === 'Amberline') next = { ...next, level: partGlow[k] };
      tones.push(next);
    });
    tones.push({ ...tones.at(-1)!, rgb: [255, 226, 168], rough: 0.2 }); // out of the speakers and into the room
    const place = knots.map((o) => {
      const d = o.p.i - along;
      return { ...o, X: d * W + o.x + (o.drift ? clamp(d, -1, 1) * W * 0.07 : 0) - (o.end ? clamp(d) * W * 0.42 : 0), Y: o.y - (o.fixed ? 0 : o.p.pan || 0) };
    });
    const stopX = place.at(-1)!.X,
      head = W * (0.2 + 0.46 * clamp(along)),
      k = Math.min(1, 0.62 + W / 3600),
      pts: Point[] = [];
    let n = 0;
    const last = Math.min(W + 20, stopX);
    for (let X = Math.max(-20, place[0].X), on = X <= last; on; X = Math.min(X + 5, last)) {
      on = X < last;
      const free = smooth(clamp((stopX - X) / 260)); // held still where it goes into the plug
      while (n < place.length - 2 && place[n + 1].X < X) n++;
      const a = place[n],
        b = place[n + 1],
        u = smooth(clamp((X - a.X) / (b.X - a.X || 1))),
        wx = along * W + X;
      const slack = a.slack || b.slack ? a.slack + (b.slack - a.slack) * u : Math.sin(u * Math.PI) ** 2 * (a.p === b.p ? 0 : 1);
      let Y = a.Y + (b.Y - a.Y) * u + slack * free * (sway + 3.5 * Math.sin(t * 1.1 + wx / 300));
      const v = (Y - stage.hand.y) / 80,
        hx = (X - stage.hand.x) / 110; // the pointer nudges it aside
      Y += free * 44 * v * Math.exp(-v * v - hx * hx);
      let tone = tones[0];
      for (let g = 0; g < gearAt.length; g++) if (X > place[gearAt[g]].X) tone = tones[g + 1];
      const reach = clamp((head - X) / 90) * tone.level;
      pts.push({ X, Y, tone, reach, nx: 0, ny: 0, v: reach * (0.3 + (0.62 + loud * 0.9) * swell(wx, t, tone)) });
    }
    if (pts.length < 3) return;
    pts.forEach((q, i) => {
      const a = pts[Math.max(0, i - 1)],
        b = pts[Math.min(pts.length - 1, i + 1)],
        l = Math.hypot(b.X - a.X, b.Y - a.Y) || 1;
      q.nx = -(b.Y - a.Y) / l;
      q.ny = (b.X - a.X) / l;
    });
    const ribbon = (half: (q: Point) => number) => {
      p.beginPath();
      pts.forEach((q, i) => {
        const r = half(q);
        p[i ? 'lineTo' : 'moveTo'](q.X + q.nx * r, q.Y + q.ny * r);
      });
      for (let i = pts.length - 1; i >= 0; i--) {
        const q = pts[i],
          r = half(q);
        p.lineTo(q.X - q.nx * r, q.Y - q.ny * r);
      }
      p.closePath();
      p.fill();
    };
    // Black rubber on the coloured walls, brown on the black ones.
    const skin = p.createLinearGradient(0, 0, W, 0),
      i = clamp(Math.floor(along), 0, panels.length - 1),
      edge = clamp(i + 1 - along);
    const rubber = (o: Panel | undefined) => (live.mode === 'dark' ? '#6b584a' : o && o.el.dataset.wall === 'ink' ? '#5d4c40' : INK);
    skin.addColorStop(0, rubber(panels[i]));
    skin.addColorStop(edge, rubber(panels[i]));
    skin.addColorStop(edge, rubber(panels[i + 1]));
    skin.addColorStop(1, rubber(panels[i + 1]));
    p.fillStyle = skin;
    ribbon((q) => k * (8 + 7 * Math.max(0, q.v)));
    const first = pts[0].X,
      span = pts.at(-1)!.X - first,
      light = p.createLinearGradient(first, 0, first + span, 0);
    for (let g = 0; g <= 24; g++) {
      const q = pts[Math.round((g / 24) * (pts.length - 1))];
      light.addColorStop(clamp((q.X - first) / span), `rgb(${q.tone.rgb.map(Math.round).join(' ')})`);
    }
    p.fillStyle = light;
    ribbon((q) => k * q.reach * (1.6 + 8 * Math.max(0, q.v)));
    p.fillStyle = 'rgb(255 255 255 / 0.45)';
    ribbon((q) => k * q.reach * 3.2 * Math.max(0, q.v));
  };
}
