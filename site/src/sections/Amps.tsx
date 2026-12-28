import { useEffect, useLayoutEffect, useRef, useState, type CSSProperties, type RefObject } from 'react';
import { paint, rides, textOn, type Wall } from '../engine/live';
import { chooseStep, steppers } from '../engine/ride';
import { SeeAll, type Spot } from './AllGear';
import { gearNamed, Picture, pictureOf, vars } from '../text';

const AMPS: { gear: string; wall: Wall }[] = [
  { gear: 'amp.silverbell', wall: 'blue' },
  { gear: 'amp.chimewood', wall: 'violet' },
  { gear: 'amp.larkspur', wall: 'yellow' },
  { gear: 'amp.ironclad', wall: 'red' },
  { gear: 'amp.foghorn', wall: 'mint' },
];
// A wall waits off to the right until ride.ts places it.
export const WALL = 'melt absolute inset-0 -right-1 overflow-clip not-first:transform-[translateX(130vw)]';
const shapeOf = (type: string) => (gearNamed(type).width / gearNamed(type).height).toFixed(3);
const PAGE = 'grid [grid-template:minmax(0,1fr)/minmax(0,1fr)]'; // one cell, which the amp and its name share

interface Slide {
  key: number;
  amp: number;
  dir: number;
}
interface AmpShow {
  slides: Slide[];
  stage: RefObject<HTMLDivElement | null>;
  wall: RefObject<HTMLDivElement | null>;
  colour: Wall; // of the amp showing
}

/**
 * The next amp comes along the wall with its own colour, at the same pace, as
 * if the page had moved on one more stop. The wall is behind the cable and the
 * amp in front of it, so the two are drawn apart (AmpWall and Amps) and moved
 * together here.
 */
export function useAmps(): AmpShow {
  const [slides, setSlides] = useState<Slide[]>([{ key: 0, amp: 0, dir: 1 }]); // two while one takes over from the other
  const stage = useRef<HTMLDivElement>(null),
    wall = useRef<HTMLDivElement>(null),
    now = useRef({ amp: 0, key: 0 });
  useEffect(() => {
    steppers.set('gear', (amp, dir, quiet) => {
      if (amp === now.current.amp) return;
      const next = { key: now.current.key + 1, amp, dir };
      now.current = next;
      setSlides((old) => (quiet || !rides() ? [next] : [old.at(-1)!, next]));
    });
    AMPS.forEach((a) => {
      new Image().src = pictureOf(a.gear);
    });
    return () => void steppers.delete('gear');
  }, []);
  useLayoutEffect(() => {
    if (slides.length < 2) return;
    const [old, next] = stage.current!.children,
      { dir } = slides[1],
      timing = { duration: 850, easing: 'cubic-bezier(0.65, 0, 0.35, 1)', fill: 'both' } as const;
    let current = true;
    old.animate({ transform: [getComputedStyle(old).transform, `translateX(${dir * -100}vw)`] }, timing);
    wall.current!.lastElementChild!.animate({ transform: [`translateX(${dir * 134}%)`, 'none'] }, timing);
    next.animate({ transform: [`translateX(${dir * 100}vw)`, 'none'] }, timing).finished.then(
      (done) => {
        if (!current) return;
        setSlides((s) => s.slice(-1));
        done.cancel();
      },
      () => {},
    );
    return () => {
      current = false;
    };
  }, [slides]);
  return { slides, stage, wall, colour: AMPS[slides.at(-1)!.amp].wall };
}

export const AmpWall = ({ show: { slides, wall }, style }: { show: AmpShow; style: CSSProperties }) => (
  <div ref={wall} className={WALL} style={{ ...style, background: paint(AMPS[slides[0].amp].wall) }}>
    {slides.slice(1).map((s) => (
      <div key={s.key} className="soft absolute inset-0" style={vars({ '--own': paint(AMPS[s.amp].wall) })} />
    ))}
  </div>
);

export function Amps({ show: { slides, stage }, onSee }: { show: AmpShow; onSee: (spot: Spot) => void }) {
  const { amp } = slides.at(-1)!,
    { wall } = AMPS[amp];
  return (
    <section
      className="panel wall blue overflow-clip [transition:color_0.4s_0.2s] still:flex still:min-h-svh still:flex-col still:pt-88 still:pb-40 still:max-md:min-h-0 ride:pb-[6svh]"
      id="gear"
      data-wall={wall}
      data-steps={AMPS.length}
      data-path="@.amps__pic"
      aria-label="Amps"
      style={{ ...vars({ '--bg': paint(wall) }), color: textOn(wall) }}
    >
      <div className={`${PAGE} min-h-440 flex-1 max-md:min-h-300 ride:-mx-pad ride:min-h-300 ride:px-pad`} aria-live="polite" ref={stage}>
        {slides.map((s) => (
          <div key={s.key} className={`${PAGE} justify-items-center [container-type:size] [grid-area:1/1]`} style={{ color: textOn(AMPS[s.amp].wall) }}>
            <h2 className="self-start text-[min(17.4vw,46svh)]/[0.8] tracking-[-0.02em] whitespace-nowrap [grid-area:1/1]">
              {gearNamed(AMPS[s.amp].gear).name}
            </h2>
            {/* A combo is tall: it stops short of the top, so its name shows above it as a head's does. */}
            <div
              className="amps__pic relative w-[min(900px,100%,118svh,calc((100cqh-min(7.6vw,20svh))*var(--shape)))] self-end [grid-area:1/1]"
              style={vars({ '--shape': shapeOf(AMPS[s.amp].gear) })}
            >
              <Picture of={AMPS[s.amp].gear} eager className="w-full select-none [-webkit-user-drag:none] [filter:drop-shadow(0_34px_28px_rgb(0_0_0/0.38))]" />
            </div>
          </div>
        ))}
      </div>
      <div className="mt-38 grid grid-cols-[minmax(0,1fr)_auto] items-end gap-28 max-md:grid-cols-[1fr]">
        <p className="say" id="amp-text">
          {gearNamed(AMPS[amp].gear).description}
        </p>
        <div className="flex flex-wrap items-center gap-x-22 gap-y-6" role="group" aria-label="Choose an amp">
          {AMPS.map((a, i) => (
            <button
              key={a.gear}
              type="button"
              className="min-h-46 font-display text-[26px]/[1] font-bold uppercase [background:linear-gradient(currentColor,currentColor)_0_88%/0_3px_no-repeat] [transition:background-size_0.4s_var(--out)] hover:[background-size:100%_3px] aria-pressed:[background-size:100%_3px]"
              aria-pressed={i === amp}
              onClick={() => chooseStep('gear', i)}
            >
              {gearNamed(a.gear).name}
            </button>
          ))}
          <SeeAll kind="amp" onSee={onSee} className="min-h-46!" />
        </div>
      </div>
    </section>
  );
}
