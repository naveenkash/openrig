import { useEffect, useState } from 'react';
import { flushSync } from 'react-dom';
import { live, onMode, rides, type Mode } from '../engine/live';
import { GITHUB, Roll } from '../text';
import { Letters, TITLE } from './Hero';

const ITEM =
  "relative inline-flex min-h-44 items-center px-14 font-display font-bold no-underline [transition:color_0.3s] text-[20px]/[1] tracking-[0.02em] uppercase after:absolute after:inset-x-14 after:bottom-5 after:h-3 after:origin-[0_0] after:transform-[scaleX(0)] after:bg-current after:content-[''] after:[transition:transform_0.6s_var(--out)] aria-[current]:after:transform-none";
const SMALL_HIDDEN = `${ITEM} max-md:hidden`;

const KEY = 'openrig-mode';

// index.html sets data-mode before the first paint; this keeps it in step.
function ModeSwitch() {
  const [dark, setDark] = useState(false);
  const apply = (mode: Mode) => {
    live.mode = mode;
    document.documentElement.dataset.mode = mode;
    document.querySelector<HTMLMetaElement>('meta[name="theme-color"]')!.content = mode === 'dark' ? '#4c120c' : '#c92a1b';
    setDark(mode === 'dark');
    onMode.forEach((redraw) => redraw());
  };
  useEffect(() => apply(document.documentElement.dataset.mode === 'dark' ? 'dark' : 'light'), []);
  const flip = () => {
    const mode = dark ? 'light' : 'dark';
    try {
      localStorage.setItem(KEY, mode);
    } catch {
      // a private window: it just isn't remembered
    }
    if (rides() && document.startViewTransition) document.startViewTransition(() => flushSync(() => apply(mode)));
    else apply(mode);
  };
  return (
    <button
      type="button"
      className="mode -mr-4 grid h-44 w-60 place-items-center [transition:color_0.3s]"
      role="switch"
      aria-checked={dark}
      aria-label="Dark mode"
      onClick={flip}
    >
      {/* A sun that slides across and turns into a moon. */}
      <i className="h-28 w-52 rounded-[14px] border-2 p-5 before:block before:size-14 before:rounded-[50%] before:bg-current before:content-[''] before:[transition:transform_0.45s_var(--out)] dark:before:transform-[translateX(24px)] dark:before:bg-transparent dark:before:[box-shadow:inset_-4px_-2px_0_1px_currentColor]" />
    </button>
  );
}

// Once a tall section has moved up under the bar, the bar frosts over in the wall's own colour and fades out below, so there is no hard band.
export const Nav = () => (
  <header className="nav absolute inset-x-0 top-0 z-40 flex h-68 items-center justify-end px-pad text-bone ride:fixed before:pointer-events-none before:absolute before:inset-x-0 before:top-0 before:-bottom-24 before:-z-10 before:opacity-0 before:content-[''] before:[transition:opacity_0.3s] before:[background:color-mix(in_srgb,var(--nav-bg)_62%,transparent)] before:[backdrop-filter:blur(14px)] before:[mask-image:linear-gradient(#000_55%,transparent)] ride:[&.is-over]:before:opacity-100">
    {/* Starts as the hero's title and goes into the corner, letter by letter, on the way to the next section (ride.ts). Its focus ring is in em because it shrinks too. */}
    <a
      className={`brand pointer-events-none absolute top-84 right-[calc(var(--pad)-0.1em)] left-[calc(var(--pad)-0.1em)] hidden origin-[0_0] no-underline [transition:color_0.3s] before:absolute before:inset-x-0 before:inset-y-[-0.5em] before:content-[''] focus-visible:[outline:0.125em_solid] focus-visible:outline-offset-[0.1em] ride:block ride:[&.is-small]:pointer-events-auto short:top-56 ${TITLE}`}
      href="#top"
      tabIndex={-1}
      aria-label="OpenRig, back to the start"
    >
      <Letters className="ride:[animation:letter_1s_calc(var(--i)*60ms+100ms)_var(--out)_backwards] waiting:[animation-play-state:paused]" />
    </a>
    <div className="flex items-center gap-6 ride:[animation:show_0.7s_var(--out)_backwards] waiting:[animation-play-state:paused]">
      <a className={SMALL_HIDDEN} href="#rig">
        <Roll>Inside</Roll>
      </a>
      <a className={SMALL_HIDDEN} href="#listen">
        <Roll>Listen</Roll>
      </a>
      <a className={SMALL_HIDDEN} href="#gear">
        <Roll>Gear</Roll>
      </a>
      <a className={SMALL_HIDDEN} href="#captures">
        <Roll>Captures</Roll>
      </a>
      <a className={SMALL_HIDDEN} href={GITHUB}>
        <Roll>GitHub</Roll>
      </a>
      <a className={ITEM} href="#download">
        <Roll>Download</Roll>
      </a>
      <ModeSwitch />
    </div>
  </header>
);
