import { describe, expect, it } from 'vitest';
import { parse } from './decode';

describe('what the engine sends', () => {
  it('is JSON as base64, and keeps quotes, backslashes and accents', () => {
    const sent = { name: "Vintage 4×12 “Café” \\ it's", zones: [1, 2] };
    expect(parse(btoa(String.fromCharCode(...new TextEncoder().encode(JSON.stringify(sent)))))).toEqual(sent);
  });
});
