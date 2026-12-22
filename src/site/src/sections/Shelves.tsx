import { useState } from 'react';
import { gear, Heading, Picture, vars, type Gear } from '../text';

// How tall each one stands next to the others, 1 being the tallest.
const PEDAL_HEIGHTS: Record<string, number> = { eq5: 0.82, reverb: 0.8, delay: 0.97 };
function heightOf(g: Gear) {
  if (g.category === 'stomp') return PEDAL_HEIGHTS[g.type] ?? 1;
  const shape = g.height / g.width;
  return shape * (shape > 0.8 ? 0.86 : 0.95);
}

function Shelf({ title, category }: { title: string; category: 'stomp' | 'cab' }) {
  const items = gear.filter((g) => g.category === category),
    [on, setOn] = useState(2);
  return (
    <section className="panel wall silver ride:justify-center" data-wall="silver" data-path="=.shelf__row">
      <Heading>{title}</Heading>
      <ul
        className="shelf__row mt-[clamp(44px,6vw,90px)] flex items-stretch border-b-5 border-b-rubber max-md:justify-start max-md:gap-22 max-md:overflow-x-auto max-md:overflow-y-clip max-md:pt-30 max-md:[scrollbar-width:none] still:max-md:-mx-pad still:max-md:px-pad ride:mt-[5svh] ride:border-b-0 ride:max-md:w-max ride:max-md:overflow-visible ride:lg:h-[42svh] ride:lg:justify-center"
        data-in=""
        data-slide=""
      >
        {items.map((g, i) => {
          const show = () => setOn(i),
            room = category === 'stomp' ? g.width / g.height / 0.72 : 1;
          return (
            <li
              key={g.type}
              className="min-w-0 flex-[var(--f)_1_0] max-md:w-[calc(var(--f)*116px)] max-md:flex-none ride:lg:flex-[0_1_auto] ride:transform-[translateY(36px)] ride:opacity-0 ride:shown:transform-none ride:shown:opacity-100 ride:shown:[transition:transform_1.1s_var(--out)_calc(var(--i)*55ms),opacity_0.6s_calc(var(--i)*55ms)]"
              style={vars({ '--i': i, '--f': room.toFixed(2), '--tall': heightOf(g).toFixed(2) })}
            >
              <button
                type="button"
                className="relative flex h-full w-full flex-col justify-end px-[clamp(5px,0.8vw,14px)] pt-[clamp(34px,4.5vw,70px)] focus-visible:outline-offset-[-2px] ride:lg:pt-0"
                onPointerEnter={show}
                onFocus={show}
                onClick={show}
              >
                <Picture
                  of={g.type}
                  className="w-full ride:lg:h-[calc(var(--tall,1)*38svh)] ride:lg:w-auto ride:lg:max-w-none ride:lg:object-contain ride:lg:object-[50%_100%]"
                />
                <span className="sr-only">{`${g.name}: ${g.description}`}</span>
              </button>
            </li>
          );
        })}
      </ul>
      <p className="mt-22 flex min-h-[4.4em] flex-wrap items-baseline gap-x-22 gap-y-6" aria-hidden="true">
        <b key={`name ${on}`} className="font-display text-[clamp(34px,4vw,60px)]/[1] font-extrabold uppercase [animation:said_0.4s_var(--out)]">
          {items[on].name}
        </b>
        <span key={on} className="font-talk text-[clamp(20px,1.6vw,25px)]/[1.25] font-medium [animation:said_0.4s_var(--out)]">
          {items[on].description}
        </span>
      </p>
    </section>
  );
}

export const Pedals = () => <Shelf title="Nine to *stomp* on" category="stomp" />;
export const Cabs = () => <Shelf title="Seven to *stand* by" category="cab" />;

export const Rack = () => (
  <section className="panel wall ink px-0 ride:justify-center ride:pb-[3svh]" data-wall="ink" data-path=".2,.6 1,.6" data-path-small=".3,.6 .96,.9">
    <Heading className="mx-pad">Thirty-three in the *rack*</Heading>
    <p className="say mx-pad mt-28 ride:mt-[1.4svh] ride:max-w-[70ch] ride:text-[clamp(18px,2.6svh,25px)]">
      Compressors, echoes, reverbs, and a few machines that chop your playing up.
    </p>
    <ul
      className="mt-[clamp(44px,6vw,90px)] flex gap-4 overflow-x-auto px-pad py-16 [scrollbar-width:none] [background:linear-gradient(#34302d,#1f1b19)_top/100%_16px_no-repeat,linear-gradient(#34302d,#1f1b19)_bottom/100%_16px_no-repeat,#050404] ride:mt-[4svh] ride:w-max ride:cursor-grab ride:overflow-visible ride:will-change-transform"
      data-slide=""
      aria-label="Studio rack units"
    >
      {gear
        .filter((g) => g.category === 'rack')
        .map((g) => (
          <li key={g.type} className="w-[clamp(180px,17vw,250px)] flex-none ride:w-[min(17vw,17svh)] ride:min-w-118">
            <Picture of={g.type} className="w-full select-none [-webkit-user-drag:none]" />
            <div className="px-12 pt-16 pb-20 ride:px-8 ride:pt-[1.4svh] ride:pb-[1.6svh]">
              <b className="block font-display text-[25px]/[1] font-bold ride:text-[20px]">{g.name}</b>
              <span className="mt-7 block text-[15px]/[1.4] opacity-80 ride:text-[14px]/[1.3] ride:snug:hidden">{g.description}</span>
            </div>
          </li>
        ))}
    </ul>
  </section>
);
