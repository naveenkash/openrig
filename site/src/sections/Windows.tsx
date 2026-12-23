import { useEffect, useLayoutEffect, useRef, useState } from 'react';
import { isStill } from '../engine/live';
import { chooseStep, steppers } from '../engine/ride';
import { SCENES } from '../engine/scenes';
import { Heading, Say, vars } from '../text';

const VIEWS = [
  {
    id: 'rig',
    name: 'Rig',
    colour: 'red',
    text: 'The whole chain on one screen. Click a block to bring it up at full size, or split the signal into two or three paths.',
  },
  {
    id: 'pedals',
    name: 'Pedalboard',
    colour: 'yellow',
    text: 'Every stomp has its own footswitch, and the bar below swaps each one for another without leaving the board.',
  },
  { id: 'cab', name: 'Cab and mics', colour: 'violet', text: 'Two microphones to drag, a room to mix in, and nineteen kinds of speaker to fit in the box.' },
  {
    id: 'mixer',
    name: 'Mixer',
    colour: 'mint',
    text: 'A strip for each mic, the room, every amp and your clean DI, each with a meter reading its own signal.',
  },
  { id: 'presets', name: 'Presets', colour: 'blue', text: '23 to start from, sorted by style and character. Yours are saved as files in Documents.' },
  { id: 'looper', name: 'Looper', colour: 'red', text: 'Two tracks with overdub, undo and a click. In the standalone app.' },
  {
    id: 'recorder',
    name: 'Recorder',
    colour: 'silver',
    text: 'Eight tracks that keep the dry guitar, so you can change the amp after the take. In the standalone app.',
  },
  { id: 'tuner', name: 'Tuner', colour: 'yellow', text: 'A quick needle for the stage, or a strobe with temperaments and pitch history.' },
];
const shotOf = (view: number) => `shots/${VIEWS[view].id}.webp`;

/** Draws the open view's little picture, and only while the list is on screen. */
function useScene(open: number) {
  const list = useRef<HTMLUListElement>(null);
  useEffect(() => {
    const canvas = list.current!.children[open].querySelector('canvas')!,
      p = canvas.getContext('2d')!,
      from = performance.now();
    let frame = 0;
    const draw = (now: number) => {
      const w = canvas.clientWidth,
        h = canvas.clientHeight,
        dpr = Math.min(2, devicePixelRatio || 1);
      if (canvas.width !== Math.round(w * dpr) || canvas.height !== Math.round(h * dpr)) {
        canvas.width = Math.round(w * dpr);
        canvas.height = Math.round(h * dpr);
      }
      p.setTransform(dpr, 0, 0, dpr, 0, 0);
      p.clearRect(0, 0, w, h);
      p.lineCap = p.lineJoin = 'round';
      SCENES[VIEWS[open].id](p, w, h, isStill() ? 2.6 : (now - from) / 1000);
      if (!isStill()) frame = requestAnimationFrame(draw);
    };
    const seen = new IntersectionObserver(([e]) => {
      cancelAnimationFrame(frame);
      if (e.isIntersecting) frame = requestAnimationFrame(draw);
    });
    seen.observe(list.current!);
    return () => {
      seen.disconnect();
      cancelAnimationFrame(frame);
    };
  }, [open]);
  return list;
}

interface Shot {
  key: number;
  view: number;
  down: boolean;
  quiet: boolean;
}

export function Windows() {
  const [open, setOpen] = useState(0);
  const [shots, setShots] = useState<Shot[]>([{ key: 0, view: 0, down: true, quiet: true }]); // more than one while they change over
  const now = useRef({ view: 0, turn: 0 }),
    glass = useRef<HTMLDivElement>(null),
    list = useScene(open);

  const show = (view: number, quiet = false) => {
    if (view === now.current.view) return;
    const down = view > now.current.view,
      key = now.current.turn + 1;
    now.current = { view, turn: key };
    setOpen(view);
    const next = new Image();
    next.src = shotOf(view);
    next
      .decode()
      .catch(() => {})
      .then(() => {
        if (key === now.current.turn) setShots((old) => [...old, { key, view, down, quiet }]);
      });
  };
  useEffect(() => {
    steppers.set('rig', (step, _, quiet) => show(step, quiet));
    return () => void steppers.delete('rig');
  }, []);
  // The new window is wiped in over the old one, which gives way a little.
  useLayoutEffect(() => {
    if (shots.length < 2) return;
    const top = shots.at(-1)!,
      settle = () => setShots((s) => s.filter((o) => o.key >= top.key));
    if (top.quiet || isStill()) {
      settle();
      return;
    }
    const pictures = [...glass.current!.children],
      next = pictures.pop()!,
      timing = { duration: 900, easing: 'cubic-bezier(0.22, 1, 0.36, 1)' };
    pictures.forEach((o) => o.animate({ transform: ['none', `translateY(${top.down ? -7 : 7}%)`] }, { ...timing, fill: 'forwards' }));
    next.animate({ clipPath: [top.down ? 'inset(100% 0 0 0)' : 'inset(0 0 100% 0)', 'inset(0)'] }, timing).finished.then(settle, () => {});
  }, [shots]);

  return (
    <section
      className="panel wall ink overflow-clip [overflow-anchor:none]"
      id="rig"
      data-wall="ink"
      data-steps={VIEWS.length}
      data-path=".03,.965 .27,.965 @.glass"
      data-path-small="@.glass"
    >
      <Heading className="still:max-w-[8em]">All in one *window*</Heading>
      <div className="grid grid-cols-[minmax(290px,380px)_minmax(0,1fr)] gap-[clamp(28px,4vw,72px)] still:mt-[clamp(48px,7vw,110px)] still:items-start still:max-lg:grid-cols-[1fr] ride:mt-[2.4svh] ride:flex-1 ride:items-center ride:max-lg:grid-cols-[minmax(0,1fr)] ride:max-lg:content-center ride:max-lg:gap-[3svh]">
        {/* On a small screen the ride shows eight dots along the top, and only the open one spelled out. */}
        <ul className="ride:self-start ride:max-lg:grid ride:max-lg:w-full ride:max-lg:grid-cols-[repeat(8,1fr)]" ref={list}>
          {VIEWS.map((v, i) => (
            <li
              key={v.id}
              className={`relative border-t-3 border-t-[rgb(255_243_220/0.2)] ride:max-lg:contents ${i === open ? 'is-open' : ''}`}
              style={vars({ '--c': `var(--${v.colour})` })}
            >
              <button
                type="button"
                className={`flex w-full items-center justify-between text-left font-display leading-[1] font-bold uppercase [transition:color_0.2s,transform_0.4s_var(--out)] still:min-h-50 still:text-[clamp(28px,2.3vw,36px)] after:size-14 after:rounded-[50%] after:bg-[var(--c)] after:content-[''] after:[transition:transform_0.4s_var(--out),opacity_0.2s] ride:min-h-[min(46px,4.7svh)] ride:text-[clamp(21px,3.4svh,34px)] ride:max-lg:row-start-1 ride:max-lg:min-h-48 ride:max-lg:justify-center ride:max-lg:text-[0px] ${
                  i === open
                    ? 'text-bone'
                    : 'text-[#b3a799] after:transform-[scale(0.5)] after:opacity-55 hover:transform-[translateX(6px)] hover:text-bone ride:max-lg:hover:transform-none'
                }`}
                id={`v-${v.id}`}
                aria-expanded={i === open}
                aria-controls={`p-${v.id}`}
                onClick={() => chooseStep('rig', i)}
                onPointerEnter={() => {
                  new Image().src = shotOf(i);
                }}
              >
                {v.name}
              </button>
              <div
                className={`ride:max-lg:col-span-full ride:max-lg:row-start-2 ${
                  i === open
                    ? 'visible grid grid-rows-[1fr] [transition:grid-template-rows_0.55s_var(--out),visibility_0s]'
                    : 'invisible grid grid-rows-[0fr] [transition:grid-template-rows_0.55s_var(--out),visibility_0s_0.55s] ride:max-lg:hidden'
                }`}
                id={`p-${v.id}`}
              >
                <div className="min-h-0 overflow-hidden [--wait:160ms]">
                  <canvas
                    className={`block w-full bg-[var(--c)] [transition:clip-path_0.6s_var(--out)] still:h-148 ride:h-[min(140px,13.5svh)] ${i === open ? '[clip-path:inset(0)]' : '[clip-path:inset(0_100%_0_0)]'}`}
                    aria-hidden="true"
                  />
                  <Say
                    name={v.name}
                    className="min-h-[5.3em] max-w-none pt-16 pb-14 text-[clamp(20px,1.5vw,23px)] text-pretty max-lg:min-h-0 ride:min-h-[5em] ride:pt-[1.2svh] ride:pb-[0.8svh] ride:text-[clamp(16px,2.25svh,22px)] ride:max-lg:min-h-[8em] ride:max-lg:text-[20px] ride:max-lg:before:mb-6 ride:max-lg:before:block ride:max-lg:before:font-display ride:max-lg:before:text-[32px]/[1] ride:max-lg:before:font-extrabold ride:max-lg:before:uppercase ride:max-lg:before:content-[attr(data-name)]"
                  >
                    {v.text}
                  </Say>
                </div>
              </div>
            </li>
          ))}
        </ul>
        <div className="still:mr-[calc(-1*var(--pad)-6vw)] still:max-lg:mr-0 max-lg:order-[-1] ride:-mr-pad ride:self-start">
          <div
            className="glass relative aspect-[1440/900] overflow-hidden rounded-[12px] bg-[#0c0c0e] [box-shadow:0_0_0_1px_rgb(255_255_255/0.12),0_60px_120px_-30px_#000] ride:w-[min(100%,112svh)] ride:transform-[scale(calc(1-max(var(--d,0),0)*0.07))] ride:max-lg:w-full"
            id="glass"
            ref={glass}
          >
            {shots.map((s) => (
              <img
                key={s.key}
                className="absolute inset-0 h-full w-full"
                src={shotOf(s.view)}
                width="2000"
                height="1250"
                alt={`OpenRig: ${VIEWS[s.view].name}`}
              />
            ))}
          </div>
        </div>
      </div>
    </section>
  );
}
