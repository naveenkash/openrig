export const clamp = (v: number, lo = 0, hi = 1) => Math.min(hi, Math.max(lo, v));
export const smooth = (u: number) => u * u * (3 - 2 * u);

/** Where an element sits inside one of its ancestors, transforms left out. */
export const placeOf = (el: HTMLElement, root: HTMLElement) => {
  let x = 0,
    y = 0;
  const centred = getComputedStyle(el).translate.startsWith('-50%'),
    w = el.offsetWidth,
    h = el.offsetHeight;
  for (let e: HTMLElement | null = el; e && e !== root; e = e.offsetParent as HTMLElement | null) {
    x += e.offsetLeft;
    y += e.offsetTop;
  }
  return centred ? { x: x - w / 2, y: y - h / 2, w, h } : { x, y, w, h };
};
