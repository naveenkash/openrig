import { BUTTON, Heading, Roll, vars } from '../text';

// The name, across the whole screen. The navbar draws it with the same type.
export const TITLE =
  'text-center font-display text-[min(32.6vw,54svh)]/[0.86] font-extrabold tracking-[-0.02em] whitespace-nowrap select-none max-md:text-[33.4vw] short:text-[44svh]';
export const Letters = ({ className = '' }: { className?: string }) =>
  [...'OpenRig'].map((letter, i) => (
    <span
      key={i}
      className="inline-block origin-[0_0] m-[-0.04em_-0.02em_-0.2em] p-[0.04em_0.02em_0.2em] [clip-path:inset(-0.3em_-1em_0_-1em)] motion-reduce:[clip-path:none]"
      aria-hidden="true"
    >
      <span className={`inline-block ${className}`} style={vars({ '--i': i })}>
        {letter}
      </span>
    </span>
  ));

export const Hero = () => (
  <section
    className="panel wall red hero flex flex-col overflow-hidden still:min-h-svh still:pt-74 still:pb-32 still:max-md:min-h-0 still:max-md:pt-88 ride:transform-none ride:short:pt-56 ride:short:pb-14"
    id="top"
    data-wall="red"
    data-path="0.975,1.12"
  >
    {/* On the ride this only keeps the place: the name you see is the navbar's, drawn over it. */}
    <h1 aria-label="OpenRig" className={`relative mx-[-0.1em] ride:opacity-0 ${TITLE}`}>
      <Letters />
    </h1>
    <div className="relative mt-auto grid grid-cols-[1fr_minmax(0,480px)_auto] items-end gap-x-64 gap-y-24 max-xl:grid-cols-[1fr_auto] max-md:grid-cols-[1fr] max-md:gap-x-16 max-md:gap-y-16 short:gap-x-32 short:gap-y-6 ride:[animation:show_0.7s_var(--out)_backwards] waiting:[animation-play-state:paused]">
      <p className="max-w-[12em] font-display text-[clamp(32px,3.5vw,56px)]/[1] font-bold text-balance max-xl:col-span-full max-xl:max-w-none max-md:text-[34px] short:text-[26px]">
        A whole guitar rig, free and open source.
      </p>
      <div>
        <p className="font-talk text-[clamp(17px,1.3vw,20px)]/[1.45] font-medium tracking-[-0.006em] text-pretty short:text-[15px]/[1.35]">
          Plug in a guitar or bass and play through thirty-four amps, twenty-nine cabs, fifty-four pedals and thirty-nine rack units, all in one window.
        </p>
        <p className="mt-10 text-[16px]/[1.4] max-md:text-[15px] short:hidden">
          For macOS, with Windows and Linux coming soon. As a VST3, AU or CLAP plugin, or as its own app.
        </p>
      </div>
      <div className="flex items-center gap-28">
        <a className={BUTTON} href="#download">
          <Roll>Download</Roll>
        </a>
        <a
          className="inline-flex min-h-44 items-center font-display text-[21px]/[1] font-bold tracking-[0.02em] whitespace-nowrap uppercase underline-offset-6"
          href="#listen"
        >
          Hear it first
        </a>
      </div>
    </div>
  </section>
);

export const Follow = () => (
  <section
    className="panel wall red flex still:min-h-svh still:items-center ride:items-start ride:justify-center ride:pb-[24svh]"
    id="cable"
    data-wall="red"
    data-path=".56,.86"
  >
    <Heading className="max-w-[5.6em] transform-none text-[min(17vw,40svh)] max-md:text-[27vw]">Follow the *cable.*</Heading>
  </section>
);
