import { describe, expect, it } from 'vitest';
import { centsFigure } from './tunerFigure';

describe('the cents figure', () => {
  it('signs an offset the figure can show', () => {
    expect(centsFigure(12.34)).toBe('+12.3');
    expect(centsFigure(-0.05)).toBe('−0.1');
    expect(centsFigure(0.05)).toBe('+0.1');
    expect(centsFigure(-50)).toBe('−50.0');
  });

  it('prints an offset that rounds to 0.0 as zero itself is printed', () => {
    expect(centsFigure(0)).toBe('±0.0');
    expect(centsFigure(0.04)).toBe('±0.0');
    expect(centsFigure(-0.04)).toBe('±0.0');
    expect(centsFigure(-0)).toBe('±0.0');
  });
});
