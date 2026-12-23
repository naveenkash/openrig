import { BUTTON, DownArrow, GITHUB, Heading, RELEASE, Roll, vars } from '../text';

export const Captures = () => (
  <section className="panel wall violet overflow-clip ride:justify-between ride:max-lg:justify-center" id="captures" data-wall="violet" data-path="@.own__amp">
    <Heading className="still:max-w-[6.4em]">Or bring *your* own amp.</Heading>
    <div className="own__amp relative mx-auto mt-[clamp(60px,8vw,130px)] w-[min(1080px,100%)] ride:order-2 ride:mt-[3svh] ride:w-[min(100%,106svh)]" data-in="">
      <img
        src="gear/nam.webp"
        width="1537"
        height="759"
        alt="The Capture Amp, which plays .nam files"
        loading="lazy"
        className="w-full [filter:drop-shadow(0_40px_34px_rgb(14_4_44/0.55))]"
      />
      <img
        src="gear/nam_loaded.webp"
        width="1537"
        height="759"
        alt=""
        loading="lazy"
        className="absolute inset-0 w-full opacity-0 shown:opacity-100 shown:[transition:opacity_0.6s_1.95s]"
      />
      <div
        className="absolute top-[53%] left-[28%] z-2 w-168 bg-yellow px-20 pt-18 pb-14 font-display text-[46px]/[1] font-extrabold text-ink [translate:-50%_-50%] max-md:[scale:0.62] motion-reduce:hidden [clip-path:polygon(0_0,calc(100%-30px)_0,100%_30px,100%_100%,0_100%)] ride:transform-[translate(26vw,-34vh)] ride:opacity-0 ride:shown:[animation:insert_2s_0.35s_cubic-bezier(0.45,0,0.15,1)_both]"
        aria-hidden="true"
      >
        .nam<small className="mt-26 block font-body text-[15px]/[1] font-medium">My own amp</small>
      </div>
    </div>
    <ul className="mt-[clamp(56px,7vw,100px)] grid grid-cols-[repeat(3,1fr)] gap-x-[clamp(28px,4vw,70px)] gap-y-28 pr-[3vw] max-md:grid-cols-[1fr] ride:order-1 ride:mt-[3svh]">
      <li className="halo">
        <b className="mb-8 block font-display text-[38px]/[1] font-extrabold">.nam</b>Neural Amp Modeler captures of real amps.{' '}
        <a href="https://www.tone3000.com">TONE3000</a> has thousands of free ones, or{' '}
        <a href="https://github.com/sdatkinson/neural-amp-modeler">capture yours</a>.
      </li>
      <li className="halo">
        <b className="mb-8 block font-display text-[38px]/[1] font-extrabold">.wav .aiff .flac</b>Impulse responses of real cabinets, in the IR Loader.
      </li>
      <li className="halo">
        <b className="mb-8 block font-display text-[38px]/[1] font-extrabold">.ngrr .at5p</b>Presets from two other rigs, rebuilt from OpenRig’s nearest gear. A
        starting point, not the same sound.
      </li>
    </ul>
  </section>
);

const DETAILS = [
  ['Price', 'Nothing. No account, no trial, no store.'],
  ['Plugs into', 'Your DAW as VST3, AU or CLAP. Or nothing at all: there’s a standalone app.'],
  ['Pedals', 'Right-click a knob and move a MIDI pedal to connect them.'],
  ['Automation', 'Sixteen parameters your DAW can draw curves for, assigned to anything in the rig.'],
  ['Second thoughts', 'Undo, and A/B between two versions of the same rig.'],
  ['On stage', 'Live Mode fills the screen and follows a four-switch foot controller and an expression pedal.'],
  ['Licence', 'AGPL-3.0. Read it, change it, and share what you make on the same terms.'],
];
export const Details = () => (
  <section className="panel wall silver ride:justify-center ride:pb-[6.5svh]" id="details" data-wall="silver" data-path=".04,.965 .96,.965">
    <Heading>The *small* print, large</Heading>
    <dl className="mt-[clamp(44px,6vw,90px)] ride:mt-[4svh]">
      {DETAILS.map(([term, text], i) => (
        <div
          key={term}
          data-in=""
          className="relative grid grid-cols-[minmax(0,0.9fr)_minmax(0,1.4fr)] items-baseline gap-24 pt-20 pb-22 max-md:grid-cols-[1fr] max-md:gap-6 before:absolute before:inset-x-0 before:top-0 before:h-3 before:bg-fg before:content-[''] ride:grid-cols-[minmax(0,0.6fr)_minmax(0,1.6fr)] ride:pt-[1.35svh] ride:pb-[1.55svh] ride:before:origin-[0_0] ride:before:transform-[scaleX(0)] ride:before:[transition:transform_1.1s_var(--out)_calc(var(--i)*70ms)] ride:[&.in]:before:transform-none"
          style={vars({ '--i': i })}
        >
          <dt className="font-display text-[clamp(32px,3.6vw,56px)]/[1] font-extrabold uppercase ride:text-[min(3.6vw,5.2svh)]">{term}</dt>
          <dd className="max-w-[56ch] text-[clamp(18px,1.5vw,22px)]/[1.4] ride:max-w-[96ch] ride:text-[clamp(16px,2.2svh,20px)]">{text}</dd>
        </div>
      ))}
    </dl>
  </section>
);

const SYSTEMS = [
  {
    name: 'macOS',
    text: '12 or later, Apple Silicon and Intel. VST3, AU, CLAP and the app. First time: System Settings, Privacy & Security, Open Anyway.',
    href: RELEASE,
  },
  { name: 'Windows', text: 'Coming soon. VST3, CLAP and the app.' },
  { name: 'Linux', text: 'Coming soon. VST3, CLAP and the app.' },
];
const ROW =
  'relative isolate -mx-pad grid grid-cols-[minmax(0,0.9fr)_minmax(0,1.4fr)_60px] items-center gap-24 border-t-3 border-t-fg px-pad py-24 max-md:grid-cols-[1fr_44px] ride:py-[1.7svh] [li:last-child>&]:border-b-3 [li:last-child>&]:border-b-fg';
const ROW_LINK =
  "group/system no-underline [transition:color_0.25s] before:absolute before:inset-0 before:-z-1 before:origin-[50%_100%] before:transform-[scaleY(0)] before:bg-ink before:content-[''] before:[transition:transform_0.4s_var(--out)] hover:text-yellow hover:before:transform-none focus-visible:text-yellow focus-visible:outline-offset-[-6px] focus-visible:before:transform-none";

/** One system. Without a download yet, it is a plain line and not a link. */
function System({ name, text, href }: { name: string; text: string; href?: string }) {
  const row = (
    <>
      <b
        className={`font-display text-[clamp(56px,9vw,148px)]/[0.84] font-extrabold tracking-[-0.02em] [transition:transform_0.5s_var(--out)] group-hover/system:transform-[translateX(14px)] ride:text-[min(9vw,11svh)] ${href ? '' : 'opacity-45'}`}
      >
        {name}
      </b>
      <span className="[text-shadow:0_0_2px_var(--halo),0_0_3px_var(--halo),0_0_4px_var(--halo)] [--halo:var(--bg)] group-hover/system:[--halo:var(--ink)] group-focus-visible/system:[--halo:var(--ink)] max-md:col-span-full max-md:row-start-2">
        {text}
      </span>
      {href && <DownArrow className="size-56 [transition:transform_0.45s_var(--out)] group-hover/system:transform-[translateY(8px)] max-md:w-42" />}
    </>
  );
  return (
    <li>
      {href ? (
        <a href={href} className={`${ROW} ${ROW_LINK}`}>
          {row}
        </a>
      ) : (
        <div className={ROW}>{row}</div>
      )}
    </li>
  );
}

export const Download = () => (
  <section className="panel wall yellow overflow-clip ride:justify-between ride:pb-[3svh]" id="download" data-wall="yellow" data-path=".02,.965 @.plug__lead">
    <Heading>Plug *in.*</Heading>
    <ul className="mt-26 ride:mt-[2.5svh]">
      {SYSTEMS.map((system) => (
        <System key={system.name} {...system} />
      ))}
    </ul>
    <div className="mt-56 flex flex-wrap items-center justify-between gap-24 ride:mt-[3svh]">
      <p className="say">Version 1.0.1. The installer isn’t signed by Apple yet, which is why your Mac asks.</p>
      <a className={BUTTON} href={GITHUB}>
        <Roll>Source on GitHub</Roll>
      </a>
    </div>
    <div className="plug group/plug relative -mx-pad mt-[clamp(24px,4svh,44px)] h-[clamp(64px,10svh,92px)]" aria-hidden="true">
      <div className="plug__lead absolute top-[12%] right-[calc(clamp(110px,17vw,260px)-64px)] aspect-[290/80] h-[76%]">
        <svg className="block h-full w-full" viewBox="1100 20 290 80">
          <rect x="1100" y="44" width="70" height="32" rx="8" style={{ fill: 'var(--rubber)' }} />
          <rect x="1160" y="28" width="126" height="64" rx="9" fill="#c92a1b" />
          <path d="M1182 28v64m16-64v64m16-64v64" stroke="#17110e" strokeOpacity=".35" strokeWidth="5" />
          <rect x="1286" y="38" width="16" height="44" fill="#8b918f" />
          <path d="M1302 48h66l5 4h8l9 8-9 8h-8l-5 4h-66z" fill="#d8dedb" />
          <path d="M1342 48v24m9-24v24" stroke="#17110e" strokeWidth="4" />
        </svg>
      </div>
      <div className="absolute right-0 z-1 flex h-full w-[clamp(110px,17vw,260px)] items-center justify-between rounded-l-[10px] bg-ink pr-pad pl-34 font-script text-[clamp(28px,3vw,44px)]/[1] font-normal text-yellow max-lg:justify-end max-lg:text-[0px] before:absolute before:top-[24%] before:right-full before:bottom-[24%] before:w-16 before:rounded-l-[4px] before:content-[''] before:[background:linear-gradient(#f2f5f3,#8b918f_30%,#d8dedb_55%,#6d7371)]">
        Output
        <i className="size-18 rounded-[50%] bg-[#5b1a12] [transition:background-color_0.3s,box-shadow_0.6s] group-[.is-in]/plug:bg-[#ff5a41] group-[.is-in]/plug:[box-shadow:0_0_0_5px_rgb(255_90_65/0.25),0_0_26px_6px_#ff4a32]" />
      </div>
    </div>
  </section>
);

const FOOT = 'inline-flex min-h-44 items-center';
export const Footer = () => (
  <footer className="flex flex-wrap items-center gap-x-28 gap-y-6 bg-ink px-pad py-30 text-[16px] text-bone">
    <p className="mr-auto max-w-[70ch]">
      OpenRig is free software under the AGPL-3.0. Product names in the app and its pictures belong to their owners, who have nothing to do with OpenRig.
    </p>
    <a className={FOOT} href={`${GITHUB}/blob/main/LICENSE`}>
      Licence
    </a>
    <a className={FOOT} href={`${GITHUB}/blob/main/THIRD_PARTY_NOTICES.md`}>
      Third-party notices
    </a>
    <a className={FOOT} href={`${GITHUB}/blob/main/TRADEMARKS.md`}>
      Trademarks
    </a>
    <a className={FOOT} href={`${GITHUB}/issues`}>
      Report a problem
    </a>
  </footer>
);
