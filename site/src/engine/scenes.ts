// The small moving pictures in the list of app windows: one for each part of
// the app, showing what it does.
import { clamp, smooth } from './math';
import { BONE, INK } from './live';

type Pen = CanvasRenderingContext2D;
const TAU = Math.PI * 2;
const box = (p: Pen, x: number, y: number, w: number, h: number, r: number, fill: string) => {
  p.beginPath();
  p.roundRect(x, y, w, h, r);
  p.fillStyle = fill;
  p.fill();
};
const dot = (p: Pen, x: number, y: number, r: number, fill: string) => {
  p.beginPath();
  p.arc(x, y, Math.max(0, r), 0, TAU);
  p.fillStyle = fill;
  p.fill();
};
const line = (p: Pen, points: number[][], width: number, colour = INK) => {
  p.beginPath();
  points.forEach(([x, y], i) => (i ? p.lineTo(x, y) : p.moveTo(x, y)));
  p.lineWidth = width;
  p.strokeStyle = colour;
  p.stroke();
};
const bump = (d: number) => Math.exp(-d * d);

export const SCENES: Record<string, (p: Pen, w: number, h: number, t: number) => void> = {
  // A note runs along the chain and swells each block as it goes through.
  rig(p, w, h, t) {
    const y = h / 2,
      at = ((t * 0.42) % 1.25) * (w + 60) - 40;
    line(
      p,
      Array.from({ length: Math.ceil(w / 4) + 1 }, (_, i) => {
        const x = i * 4;
        return [x, y + Math.sin(x * 0.16 - t * 9) * 15 * bump((x - at) / 42)];
      }),
      6,
    );
    [0.14, 0.32, 0.56, 0.82].forEach((u, i) => {
      const on = bump((u * w - at) / 34),
        s = (i === 2 ? [84, 44] : i === 3 ? [54, 60] : [36, 54]).map((v) => v * (1 + on * 0.16));
      box(p, u * w - s[0] / 2, y - s[1] / 2, s[0], s[1], 5, INK);
      dot(p, u * w, y, 5 + on * 6, on > 0.3 ? '#f6b91f' : BONE);
    });
  },
  // Three switches, pressed in turn. The lamp follows the foot.
  pedals(p, w, h, t) {
    [0.2, 0.5, 0.8].forEach((u, i) => {
      const beat = (t * 0.8 + 3 - i) % 3,
        down = bump((beat - 0.25) / 0.12),
        on = beat > 0.25 && beat < 1.75,
        x = u * w,
        y = h * 0.62;
      if (beat > 0.25 && beat < 1.1) {
        p.globalAlpha = 1 - (beat - 0.25) / 0.85;
        p.beginPath();
        p.arc(x, y, 28 + (beat - 0.25) * 46, 0, TAU);
        p.lineWidth = 4;
        p.strokeStyle = INK;
        p.stroke();
        p.globalAlpha = 1;
      }
      dot(p, x, y, 29, INK);
      dot(p, x, y, 18 - down * 4, BONE);
      dot(p, x, h * 0.2, 8, INK);
      if (on) dot(p, x, h * 0.2, 5, '#ff4a32');
    });
  },
  // Two microphones wander over a speaker that is being driven.
  cab(p, w, h, t) {
    const x = w / 2,
      y = h / 2,
      kick = Math.abs(Math.sin(t * 3.4)) ** 6;
    [66, 48, 30].forEach((r, i) => dot(p, x, y, r + kick * (3 + i * 2), i === 1 ? '#7a5cc4' : INK));
    dot(p, x, y, 11 + kick * 5, BONE);
    [
      [-1, 0],
      [1, 2],
    ].forEach(([side, phase]) => {
      const mx = x + side * (54 + 30 * Math.sin(t * 0.9 + phase)),
        my = y + 34 * Math.sin(t * 0.7 + phase * 1.4);
      line(
        p,
        [
          [mx, my],
          [x + side * w * 0.56, my + 22],
        ],
        7,
        BONE,
      );
      dot(p, mx, my, 13, BONE);
      dot(p, mx, my, 8, side < 0 ? '#ff4a32' : '#f6b91f');
    });
  },
  // Faders ride and the bars beside them jump.
  mixer(p, w, h, t) {
    const n = 6,
      step = w / n;
    for (let i = 0; i < n; i++) {
      const x = step * (i + 0.5),
        top = 20,
        tall = h - 40,
        f = 0.5 + 0.34 * Math.sin(t * 0.8 + i * 1.7);
      box(p, x - 12, top, 4, tall, 2, INK);
      box(p, x - 22, top + tall * (1 - f) - 8, 24, 16, 3, BONE);
      box(p, x - 21, top + tall * (1 - f) - 1.5, 22, 3, 1, INK);
      const level = f * (0.45 + 0.55 * Math.abs(Math.sin(t * (4 + i * 0.6) + i)));
      for (let s = 0; s < 9; s++)
        box(p, x + 9, top + tall - (s + 1) * (tall / 9) + 2, 10, tall / 9 - 3, 1, s / 9 < level ? (s > 6 ? '#c92a1b' : INK) : 'rgb(23 17 14 / 0.16)');
    }
  },
  // The front card goes to the back of the pile.
  presets(p, w, h, t) {
    const turn = Math.floor(t * 0.8),
      u = smooth(clamp(((t * 0.8) % 1) * 1.7)),
      colours = ['#f6b91f', '#c92a1b', '#8fd0c4', '#fff3dc'];
    const card = (id: number, depth: number, lift: number) => {
      p.save();
      p.translate(w / 2 + depth * 24 - 34 + lift * w * 0.36, h / 2 - depth * 9 + 12);
      p.rotate(depth * 0.05 - 0.04 + lift * 0.3);
      box(p, -74, -43, 148, 86, 6, INK);
      box(p, -70, -39, 140, 78, 4, colours[((id % 4) + 4) % 4]);
      box(p, -56, -24, 78, 11, 2, INK);
      box(p, -56, -4, 48, 6, 2, INK);
      dot(p, 50, 20, 9, INK);
      p.restore();
    };
    if (u > 0.5) card(turn, 3 * u, Math.sin(u * Math.PI));
    for (let i = 3; i > 0; i--) card(turn + i, i - u, 0);
    if (u <= 0.5) card(turn, 3 * u, Math.sin(u * Math.PI));
  },
  // A phrase bent into a circle, with a second one laid over it.
  looper(p, w, h, t) {
    const x = w / 2,
      y = h / 2,
      now = (t * 0.32) % 1;
    (
      [
        [49, INK, 7, 0],
        [33, BONE, 5, 2],
      ] as [number, string, number, number][]
    ).forEach(([r, colour, width, seed]) => {
      for (let i = 0; i < 60; i++) {
        const u = i / 60,
          a = u * TAU - Math.PI / 2,
          since = (now - u + 1) % 1,
          size = 4 + 8 * Math.abs(Math.sin(i * 0.7 + seed) * Math.cos(i * 0.31 + seed)) + 9 * bump(since * 9);
        line(
          p,
          [
            [x + Math.cos(a) * (r - size / 2), y + Math.sin(a) * (r - size / 2)],
            [x + Math.cos(a) * (r + size / 2), y + Math.sin(a) * (r + size / 2)],
          ],
          width / 2,
          colour,
        );
      }
    });
    const a = now * TAU - Math.PI / 2;
    line(
      p,
      [
        [x, y],
        [x + Math.cos(a) * 66, y + Math.sin(a) * 66],
      ],
      4,
      '#f6b91f',
    );
    dot(p, x, y, 8, '#f6b91f');
  },
  // Tape going past the head.
  recorder(p, w, h, t) {
    const head = w * 0.62,
      colours = ['#c92a1b', '#1f4b9b', '#573b9c', INK],
      row = (h - 28) / 4;
    for (let r = 0; r < 4; r++) {
      for (let i = 0; i < w / 6 + 2; i++) {
        const n = Math.floor(t * 9) + i,
          x = i * 6 - ((t * 9) % 1) * 6;
        const loud = Math.sin(n * 0.045 + r * 1.9) > -0.35 ? 0.3 + 0.7 * Math.abs(Math.sin(n * 0.9 + r) * Math.cos(n * 0.23 + r * 2)) : 0;
        if (x > head) continue;
        const tall = Math.max(2, loud * (row - 6));
        box(p, x, 14 + row * (r + 0.5) - tall / 2, 4, tall, 1, colours[r]);
      }
    }
    line(
      p,
      [
        [head + 2, 6],
        [head + 2, h - 6],
      ],
      4,
    );
    dot(p, w - 34, 30, 9 + 2 * Math.sin(t * 5), '#c92a1b');
  },
  // The string is flat, then sharp, then there.
  tuner(p, w, h, t) {
    const cycle = t % 4.4,
      off = Math.cos(cycle * 3.2) * Math.exp(-cycle * 1.15) * -0.95,
      ok = Math.abs(off) < 0.035 && cycle > 1.5;
    const x = w / 2,
      y = h + 26,
      r = h - 8;
    for (let i = -10; i <= 10; i++) {
      const a = i * 0.085;
      line(
        p,
        [
          [x + Math.sin(a) * (r + 8), y - Math.cos(a) * (r + 8)],
          [x + Math.sin(a) * (r + (i % 5 ? 18 : 28)), y - Math.cos(a) * (r + (i % 5 ? 18 : 28))],
        ],
        i % 5 ? 3 : 5,
      );
    }
    const a = off * 0.85;
    line(
      p,
      [
        [x, y],
        [x + Math.sin(a) * r, y - Math.cos(a) * r],
      ],
      6,
      '#c92a1b',
    );
    dot(p, x, h - 6, 24, INK);
    dot(p, x, h - 6, 11, ok ? '#8fd0c4' : BONE);
  },
};
