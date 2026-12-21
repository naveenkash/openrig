// Value <-> knob-position mapping. Must match engine::ParamSpec in
// src/engine/Param.h so a knob's middle is the same value in C++ and here.
import type { ParamInfo } from '../bridge/types';

type Range = Pick<ParamInfo, 'min' | 'max' | 'skew' | 'kind'>;

function skewExponent(p: Range): number | null {
  if (p.kind !== 'continuous' || p.skew <= p.min || p.skew >= p.max) return null;
  return Math.log(0.5) / Math.log((p.skew - p.min) / (p.max - p.min));
}

export function toNormalised(p: Range, value: number): number {
  const span = p.max - p.min;
  if (span <= 0) return 0;
  const x = Math.min(1, Math.max(0, (value - p.min) / span));
  const k = skewExponent(p);
  return k === null ? x : Math.pow(x, k);
}

export function fromNormalised(p: Range, n: number): number {
  n = Math.min(1, Math.max(0, n));
  const k = skewExponent(p);
  if (k !== null) n = Math.pow(n, 1 / k);
  const v = p.min + n * (p.max - p.min);
  if (p.kind === 'toggle') return v >= 0.5 ? 1 : 0;
  if (p.kind === 'choice') return Math.round(v);
  return v;
}

export function formatValue(p: Pick<ParamInfo, 'unit' | 'kind' | 'choices'>, value: number): string {
  if (p.kind === 'toggle') return value >= 0.5 ? 'On' : 'Off';
  if (p.kind === 'choice') return p.choices?.[Math.round(value)] ?? String(Math.round(value));
  const abs = Math.abs(value);
  switch (p.unit) {
    case 'Hz':
      return abs >= 1000 ? `${(value / 1000).toFixed(abs >= 10000 ? 1 : 2)} kHz` : `${value.toFixed(abs >= 100 ? 0 : 1)} Hz`;
    case 'dB':
      return `${value > 0.05 ? '+' : ''}${value.toFixed(1)} dB`;
    case 'ms':
      return abs >= 1000 ? `${(value / 1000).toFixed(2)} s` : `${value.toFixed(abs >= 100 ? 0 : 1)} ms`;
    case 's':
      return `${value.toFixed(2)} s`;
    case '%':
      return `${value.toFixed(0)}%`;
    case '':
      return value.toFixed(abs >= 100 ? 0 : abs >= 10 ? 1 : 2);
    default:
      return `${value.toFixed(abs >= 100 ? 0 : abs >= 10 ? 1 : 2)} ${p.unit}`;
  }
}
