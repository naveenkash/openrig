import { useEffect, useLayoutEffect, useRef, useState } from 'react';
import { rides } from '../engine/live';
import { startLineup } from '../engine/lineup';
import { BUTTON, gear, Picture, smallPictureOf, vars, type Gear } from '../text';

/** How each kind stands on the stage: how tall the tallest is (cqh is a share of the stage), and how far apart they are as a share of its width (then on a phone). */
const KINDS = {
  amp: { name: 'Amps', tall: 'min(74cqh, 27vw)', small: 'min(80cqh, 33vw)', apart: [0.52, 0.8] },
  stomp: { name: 'Pedals', tall: 'min(90cqh, 60vw)', small: 'min(88cqh, 100vw)', apart: [0.2, 0.46] },
  cab: { name: 'Cabs', tall: 'min(88cqh, 50vw)', small: 'min(82cqh, 78vw)', apart: [0.32, 0.72] },
  rack: { name: 'Rack', tall: 'min(92cqh, 60vw)', small: 'min(88cqh, 100vw)', apart: [0.2, 0.46] },
} as const;
export type Kind = keyof typeof KINDS;
const ORDER = Object.keys(KINDS) as Kind[];
const allOf = (kind: Kind) => gear.filter((g) => g.category === kind);

/** The piece on show, as it is kept in the page's address: #gear/stomp/drive.gold */
export interface Spot {
  kind: Kind;
  type?: string;
}
export const addressOf = ({ kind, type }: Spot) => `#gear/${kind}${type ? `/${type}` : ''}`;
export function spotAt(hash: string): Spot | null {
  const [, kind, type] = hash.match(/^#gear\/(\w+)(?:\/([\w.]+))?$/) ?? [];
  return ORDER.includes(kind as Kind) ? { kind: kind as Kind, type } : null;
}

// The line under a choice sits at the foot of the button, clear of the letters.
const PICK =
  'min-h-44 flex-none font-display font-bold whitespace-nowrap uppercase [background:linear-gradient(currentColor,currentColor)_0_100%/0_3px_no-repeat] [transition:background-size_0.4s_var(--out)] hover:[background-size:100%_3px] focus-visible:outline-offset-[-3px] aria-pressed:[background-size:100%_3px]';

export const SeeAll = ({ kind, onSee, className = '' }: { kind: Kind; onSee: (spot: Spot) => void; className?: string }) => (
  <button type="button" className={`${BUTTON} ${className}`} onClick={() => onSee({ kind })}>
    See all {allOf(kind).length}
  </button>
);

function Stage({ items, at, kind }: { items: Gear[]; at: number; kind: Kind }) {
  const tallest = Math.max(...allOf(kind).map((g) => g.height)),
    about = items.map((g, i) => ({ g, i })).filter(({ i }) => Math.abs(i - at) <= 4);
  return (
    <div data-stage="" className="[container-type:size] relative min-h-0 flex-1 cursor-grab touch-none select-none active:cursor-grabbing" aria-hidden="true">
      {about.map(({ g, i }) => (
        <b
          key={g.type}
          data-title={i}
          className="pointer-events-none absolute top-[3%] left-1/2 font-display leading-[0.8] font-extrabold tracking-[-0.02em] whitespace-nowrap uppercase will-change-transform"
          style={{ fontSize: `min(60cqh, ${Math.round(188 / Math.max(6, g.name.length))}vw)` }}
        >
          {g.name}
        </b>
      ))}
      {about.map(({ g, i }) => (
        <div key={g.type} data-slot={i} className="absolute bottom-0 left-1/2 origin-bottom will-change-transform">
          <Picture
            of={g.type}
            eager
            className="pointer-events-auto w-auto max-w-none [-webkit-user-drag:none] [filter:drop-shadow(0_26px_22px_rgb(0_0_0/0.36))]"
            style={{ height: `calc(var(--tall) * ${(0.5 + (0.5 * g.height) / tallest).toFixed(3)})` }}
          />
        </div>
      ))}
    </div>
  );
}

const About = ({ piece, at, of }: { piece?: Gear; at: number; of: number }) => (
  <div
    className="grid min-h-104 content-start gap-x-40 gap-y-4 pt-22 max-md:min-h-150 max-md:pt-16 md:grid-cols-[minmax(0,1fr)_minmax(0,1.3fr)]"
    aria-live="polite"
  >
    <p className="font-script text-[clamp(30px,3.4vw,52px)]/[1]">
      {piece ? piece.group : 'Nothing by that name'} <small className="font-body text-[16px] font-semibold tabular-nums">{piece && `${at + 1} of ${of}`}</small>
    </p>
    {piece && (
      <p key={piece.type} className="max-w-[46ch] font-talk text-[clamp(18px,1.5vw,23px)]/[1.3] font-medium [animation:said_0.5s_var(--out)]">
        <span className="sr-only">{piece.name}. </span>
        {piece.description}
        {piece.basedOn && <b className="mt-4 block font-body text-[16px] font-semibold">Based on {piece.basedOn}</b>}
      </p>
    )}
  </div>
);

function LineUp({ all, items, at, onPick }: { all: Gear[]; items: Gear[]; at: number; onPick: (i: number) => void }) {
  const tallest = Math.max(...all.map((g) => g.height)),
    flat = all[0].category === 'amp',
    wide = flat || all[0].category === 'cab'; // smaller on a phone, so more of them fit
  return (
    <div data-line="" className="relative h-130 touch-none" role="group" aria-label="All of them">
      {all.map((g) => {
        const i = items.indexOf(g),
          high = flat ? 34 : Math.round(38 + (26 * g.height) / tallest);
        return (
          <button
            key={g.type}
            type="button"
            data-small={g.type}
            className="absolute bottom-0 left-0 origin-bottom transform-[translateY(200px)] will-change-transform"
            tabIndex={i === at ? 0 : -1}
            aria-label={g.name}
            aria-current={i === at}
            disabled={i < 0}
            onClick={() => onPick(i)}
          >
            <img
              src={smallPictureOf(g.type)}
              alt=""
              className="block max-w-none select-none [-webkit-user-drag:none]"
              style={{ height: wide ? `min(${high}px, ${(high * 0.17).toFixed(1)}vw)` : high, aspectRatio: `${g.width} / ${g.height}` }}
            />
          </button>
        );
      })}
    </div>
  );
}

/** All the gear, one piece at a time on a stage, with the lot of it lined up below to sweep through. */
export function AllGear({
  spot,
  leaving,
  onMove,
  onClose,
  onGone,
}: {
  spot: Spot;
  leaving: boolean;
  onMove: (spot: Spot) => void;
  onClose: () => void;
  onGone: () => void;
}) {
  const box = useRef<HTMLDialogElement>(null),
    groups = useRef<HTMLDivElement>(null),
    motion = useRef<ReturnType<typeof startLineup>>(null),
    [words, setWords] = useState(''),
    [at, setAt] = useState(0),
    { kind } = spot,
    { name, tall, small, apart } = KINDS[kind];
  const all = allOf(kind),
    sought = words.trim().toLowerCase(),
    items = all.filter((g) => `${g.name} ${g.group} ${g.description} ${g.basedOn}`.toLowerCase().includes(sought)),
    piece = items[at] as Gear | undefined,
    showing = `${kind} ${sought}`;
  const now = useRef({ items, spot, onMove });
  useLayoutEffect(() => {
    now.current = { items, spot, onMove };
  });
  useLayoutEffect(() => {
    const dialog = box.current!;
    dialog.showModal();
    motion.current = startLineup(dialog, { reach: setAt, rest: (i) => now.current.onMove({ kind: now.current.spot.kind, type: now.current.items[i].type }) });
    return () => {
      motion.current!.stop();
      dialog.close(); // puts the focus back on the button that opened it
    };
  }, []);
  useLayoutEffect(() => {
    const { items, spot } = now.current,
      start = Math.max(
        0,
        items.findIndex((g) => g.type === spot.type),
      ); // a refresh or a search stays on the piece it was on, if it is still there
    setAt(start);
    motion.current!.show(items, start);
  }, [showing]);
  useEffect(() => {
    if (!leaving) return;
    if (!rides()) return onGone();
    box.current!.animate({ transform: ['none', 'translateX(100%)'] }, { duration: 480, easing: 'cubic-bezier(0.65, 0, 0.35, 1)', fill: 'forwards' }).onfinish =
      onGone;
  }, [leaving, onGone]);
  useEffect(() => {
    groups.current!.querySelector('[aria-pressed=true]')?.scrollIntoView({ inline: 'center', block: 'nearest', behavior: rides() ? 'smooth' : 'instant' });
  }, [piece?.group]);
  const keys = (e: React.KeyboardEvent) => {
    e.stopPropagation(); // they would move the page underneath
    const by = { ArrowRight: 1, ArrowDown: 1, ArrowLeft: -1, ArrowUp: -1, PageDown: 5, PageUp: -5, Home: -all.length, End: all.length }[e.key];
    if (!by || (e.target as Element).matches('input')) return;
    e.preventDefault();
    motion.current!.step(by);
  };
  return (
    <dialog
      ref={box}
      className="m-0 h-dvh max-h-none w-full max-w-none overflow-clip border-0 bg-bg p-0 text-fg [--tall:var(--tall-small)] [animation:arrive_0.8s_var(--out)] backdrop:bg-transparent md:[--tall:var(--tall-wide)]"
      style={vars({ '--tall-wide': tall, '--tall-small': small })}
      data-apart={apart[0]}
      data-apart-small={apart[1]}
      aria-label="All the gear"
      onCancel={(e) => {
        e.preventDefault();
        onClose();
      }}
      onKeyDown={keys}
    >
      <canvas data-sand="" className="pointer-events-none absolute inset-0 h-full w-full" aria-hidden="true" />
      <div className="halo relative flex h-full flex-col px-pad pt-14 pb-14">
        <div className="flex items-center gap-x-[clamp(12px,2vw,30px)]">
          {ORDER.map((k) => (
            <button key={k} type="button" className={`${PICK} text-[clamp(22px,2.2vw,32px)]/[1]`} aria-pressed={k === kind} onClick={() => onMove({ kind: k })}>
              {KINDS[k].name}
            </button>
          ))}
          <button type="button" className={`${BUTTON} ml-auto min-h-44! px-20! max-md:px-14!`} onClick={onClose}>
            Close
          </button>
        </div>
        <div className="mt-2 flex items-center gap-x-22 max-md:flex-col max-md:items-stretch">
          <input
            type="search"
            className="min-h-44 w-230 flex-none rounded-none border-0 border-b-3 border-b-current bg-transparent p-0 outline-none! focus:shadow-[0_2px_0_currentColor] font-talk text-[18px] text-fg placeholder:text-fg placeholder:opacity-80 max-md:w-full"
            placeholder="Name, sound or brand"
            aria-label={`Search ${name.toLowerCase()}`}
            value={words}
            onChange={(e) => setWords(e.target.value)}
          />
          <div key={kind} ref={groups} className="flex gap-x-20 overflow-x-auto [scrollbar-width:none]" role="group" aria-label="Go to">
            {[...new Set(items.map((g) => g.group))].map((group) => (
              <button
                key={group}
                type="button"
                className={`${PICK} text-[20px]/[1]`}
                aria-pressed={group === piece?.group}
                onClick={() => motion.current!.go(items.findIndex((g) => g.group === group))}
              >
                {group}
              </button>
            ))}
          </div>
        </div>
        <Stage items={items} at={at} kind={kind} />
        <About piece={piece} at={at} of={items.length} />
        <LineUp all={all} items={items} at={at} onPick={(i) => motion.current!.go(i)} />
        <p className="mt-10 text-[13px]/[1.3]">Real product names belong to their owners, who have nothing to do with OpenRig.</p>
      </div>
    </dialog>
  );
}
