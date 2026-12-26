// Draws the scope panel's screen: the grid with its figures, then the guitar
// behind and the sound in front.
import type { ScopeReading } from '../bridge/types';
import { loudest, nextRange, placeOfHz, settle, type WaveRange } from '../state/scope';

export const GUITAR = '#4aa3ff';
export const SOUND = '#f2c14e';
const GRID = 'rgba(255, 255, 255, 0.07)';
const AXIS = 'rgba(255, 255, 255, 0.16)';
const FIGURES = '#8b8f98';

const FIGURES_HEIGHT = 16; // the strip under a spectrum for its frequencies
const TOP_DB = 0;
const BOTTOM_DB = -90;
const LEVELS = [-20, -40, -60, -80];

// What the next drawing needs to know of the last ones.
export interface ScopeMemory {
  wave: WaveRange;
  in: number[];
  out: number[];
}
export const freshMemory = (): ScopeMemory => ({ wave: { range: 0.25, smallFor: 0 }, in: [], out: [] });

export function paintScope(ctx: CanvasRenderingContext2D, w: number, h: number, reading: ScopeReading | undefined, memory: ScopeMemory) {
  ctx.clearRect(0, 0, w, h);
  ctx.font = '600 10px Inter, sans-serif';
  ctx.textBaseline = 'middle';
  ctx.lineJoin = 'round';
  if (reading?.view === 'spectrum') paintSpectrum(ctx, w, h, reading, memory);
  else if (reading) paintWave(ctx, w, h, reading, memory);
}

function line(ctx: CanvasRenderingContext2D, colour: string, x1: number, y1: number, x2: number, y2: number) {
  ctx.strokeStyle = colour;
  ctx.lineWidth = 1;
  ctx.beginPath();
  ctx.moveTo(x1, y1);
  ctx.lineTo(x2, y2);
  ctx.stroke();
}

function trace(ctx: CanvasRenderingContext2D, points: [number, number][], colour: string) {
  ctx.beginPath();
  points.forEach(([x, y], i) => (i ? ctx.lineTo(x, y) : ctx.moveTo(x, y)));
  ctx.strokeStyle = colour;
  ctx.lineWidth = 1.6;
  ctx.stroke();
}

function paintWave(ctx: CanvasRenderingContext2D, w: number, h: number, reading: ScopeReading & { view: 'wave' }, memory: ScopeMemory) {
  const guitar = reading.in.map((v) => v / 10000);
  const sound = reading.out.map((v) => v / 10000);
  memory.wave = nextRange(memory.wave, Math.max(loudest(guitar), loudest(sound)));
  const { range } = memory.wave;
  const middle = h / 2;
  for (let i = 1; i < 10; i++) line(ctx, GRID, (w * i) / 10, 0, (w * i) / 10, h);
  for (const at of [-0.5, 0.5]) line(ctx, GRID, 0, middle - at * middle, w, middle - at * middle);
  line(ctx, AXIS, 0, middle, w, middle);
  const draw = (values: number[], colour: string) => {
    const step = w / Math.max(1, values.length - 1);
    trace(
      ctx,
      values.map((v, i) => [(i - reading.shift) * step, middle - (v / range) * middle]),
      colour,
    );
  };
  draw(guitar, GUITAR);
  draw(sound, SOUND);
  ctx.fillStyle = FIGURES;
  ctx.textAlign = 'left';
  ctx.fillText(`±${range * 100}%`, 6, 10);
  ctx.textAlign = 'right';
  ctx.fillText(`${reading.ms} ms`, w - 6, h - 9);
}

function paintSpectrum(ctx: CanvasRenderingContext2D, w: number, height: number, reading: ScopeReading & { view: 'spectrum' }, memory: ScopeMemory) {
  const h = height - FIGURES_HEIGHT;
  const inDb = (values: number[]) => values.map((v) => v / 10);
  memory.in = settle(memory.in, inDb(reading.in));
  memory.out = settle(memory.out, inDb(reading.out));
  const y = (db: number) => ((TOP_DB - db) / (TOP_DB - BOTTOM_DB)) * h;
  const x = (hz: number) => placeOfHz(hz, reading.hz) * w;
  ctx.fillStyle = FIGURES;
  for (const db of LEVELS) line(ctx, GRID, 0, y(db), w, y(db));
  ctx.textAlign = 'center';
  for (const hz of [50, 100, 200, 500, 1000, 2000, 5000, 10000]) {
    line(ctx, GRID, x(hz), 0, x(hz), h);
    ctx.fillText(hz < 1000 ? `${hz}` : `${hz / 1000}k`, x(hz), h + 8);
  }
  const draw = (values: number[], colour: string, fill: string) => {
    if (!values.length) return;
    const points = values.map((db, i): [number, number] => [(i / (values.length - 1)) * w, Math.max(0, Math.min(h, y(db)))]);
    ctx.beginPath();
    ctx.moveTo(0, h);
    points.forEach(([px, py]) => ctx.lineTo(px, py));
    ctx.lineTo(w, h);
    ctx.fillStyle = fill;
    ctx.fill();
    trace(ctx, points, colour);
  };
  draw(memory.in, GUITAR, 'rgba(74, 163, 255, 0.12)');
  draw(memory.out, SOUND, 'rgba(242, 193, 78, 0.12)');
  ctx.fillStyle = FIGURES;
  ctx.textAlign = 'left';
  for (const db of LEVELS) ctx.fillText(`−${-db} dB`, 6, y(db) - 7);
}
