// What the frame loop reads from the page. React sets these; nothing here
// causes a render, so the cable and the sand can look 60 times a second.
export type Mode = 'light' | 'dark';
export type Wall = 'red' | 'yellow' | 'blue' | 'mint' | 'violet' | 'silver' | 'ink';
export type PartName = 'Compressor' | 'Overdrive' | 'Amberline' | 'Delay';

export const INK = '#17110e';
export const BONE = '#fff3dc';

export const live = {
  mode: 'light' as Mode,
  parts: { Compressor: 1, Overdrive: 1, Amberline: 1, Delay: 1 } as Record<PartName, number>, // 1 on, 0 off
  covered: false, // all the gear is open over the page
  playing: false,
  push: 0, // how loud the clip is right now
};

/** Things to redraw when the page turns light or dark. */
export const onMode = new Set<() => void>();

const PALE: string[] = ['yellow', 'mint', 'silver'];
export const isPale = (wall: string) => PALE.includes(wall);
export const textOn = (wall: string) => (isPale(wall) ? 'var(--on-pale)' : 'var(--bone)');
export const paint = (wall: string) => `var(--wall-${wall})`;

/** True unless the visitor asked for less motion: then the page just stacks up. */
export const rides = () => document.documentElement.classList.contains('ride');
export const isStill = () => matchMedia('(prefers-reduced-motion: reduce)').matches;
