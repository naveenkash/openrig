import { useEffect, useLayoutEffect, useMemo, useRef, useState } from 'react';
import peaks from '../data/peaks.json';
import { isStill, live, onMode } from '../engine/live';
import { LENGTH, Player, type Side } from '../engine/player';
import { DownArrow, Heading, vars } from '../text';

const PEAKS: Record<string, Record<Side, number[]>> = peaks;
const SONGS = [
  { id: 'amber-crunch', name: 'Amber Crunch', text: 'straight into a 4x12', cab: 'cab_vintage412' },
  { id: 'tape-slap', name: 'Tape Slap', text: 'twang, one quick repeat', cab: 'cab_studio212' },
  { id: 'velvet-tremolo', name: 'Velvet Tremolo', text: 'clean, slow pulse', cab: 'cab_open112' },
  { id: 'sunday-rotary', name: 'Sunday Rotary', text: 'a spinning speaker', cab: 'cab_vintage412' },
  { id: 'jet-stream', name: 'Jet Stream', text: 'crunch through a phaser', cab: 'cab_vintage412' },
  { id: 'black-iron', name: 'Black Iron', text: 'two high-gain amps, wide', cab: 'cab_modern412' },
  { id: 'last-encore', name: 'Last Encore', text: 'lead, stereo delay', cab: 'cab_vintage412' },
  { id: 'northern-lights', name: 'Northern Lights', text: 'clean into shimmer', cab: 'cab_open112' },
];
// Where the speakers are in each cab's picture: x, y and radius, in %.
const FOUR = [
  [28.9, 27.7, 16.8],
  [71.1, 27.7, 16.8],
  [28.9, 67, 16.8],
  [71.1, 67, 16.8],
];
const SPEAKERS: Record<string, number[][]> = {
  cab_vintage412: FOUR,
  cab_modern412: FOUR,
  cab_open112: [[50, 46.6, 32.6]],
  cab_studio212: [
    [28, 47, 20.2],
    [72, 47, 20.2],
  ],
};

const GLYPH = 'size-30 [grid-area:1/1] [transition:opacity_0.2s,scale_0.2s]';
const SONG =
  'group/song flex min-h-48 w-full items-baseline gap-16 py-3 text-left text-[color:color-mix(in_srgb,var(--fg)_62%,transparent)] [transition:color_0.2s,transform_0.45s_var(--out)] hover:transform-[translateX(8px)] hover:text-fg aria-pressed:text-fg ride:min-h-[min(44px,4.7svh)] ride:p-0 ride:max-lg:min-h-40';
const SIDE =
  'relative min-h-54 px-20 font-display text-[21px]/[1] font-bold whitespace-nowrap uppercase [transition:color_0.2s] aria-pressed:text-ink focus-visible:outline-offset-[-4px] focus-visible:[outline-color:var(--bone)] ride:min-h-46';

const clock = (t: number) => `0:${String(Math.floor(t)).padStart(2, '0')}`;

/** The cab the preset plays through. Its cones are moved by the sound, in Listen. */
function Cab({ type }: { type: string }) {
  const box = useRef<HTMLDivElement>(null),
    was = useRef(type);
  useLayoutEffect(() => {
    if (was.current !== type && !isStill())
      box.current!.animate({ transform: ['translateX(5%)', 'none'], opacity: [0, 1] }, { duration: 600, easing: 'cubic-bezier(0.22, 1, 0.36, 1)' });
    was.current = type;
  }, [type]);
  return (
    <div
      className="cab relative w-[min(100%,620px,72svh)] justify-self-center [transition:opacity_0.35s,filter_0.35s] max-lg:w-[min(74vw,420px)] group-data-[side=dry]/listen:opacity-35 group-data-[side=dry]/listen:[filter:grayscale(1)] ride:order-2 ride:w-[min(100%,60svh)] ride:transform-[translate3d(calc(var(--d,0)*7vw),0,0)] ride:max-lg:order-[-1] ride:max-lg:w-[min(44vw,24svh)]"
      aria-hidden="true"
    >
      <div className="relative will-change-transform" ref={box}>
        <img src={`gear/${type}.webp`} alt="" className="w-full [filter:drop-shadow(0_40px_30px_rgb(10_50_44/0.45))]" />
        {SPEAKERS[type].map(([x, y, r], i) => (
          <div
            key={i}
            className="cone absolute inset-0 origin-[var(--x)_var(--y)] [background-size:100%_100%] will-change-transform [clip-path:circle(var(--r)_at_var(--x)_var(--y))]"
            style={{ backgroundImage: `url(gear/${type}.webp)`, ...vars({ '--x': `${x}%`, '--y': `${y}%`, '--r': `${r}%` }) }}
          />
        ))}
      </div>
    </div>
  );
}

export function Listen() {
  const [song, setSong] = useState(SONGS[0]),
    [side, setSide] = useState<Side>('rig'),
    [on, setOn] = useState(false),
    [failed, setFailed] = useState(false);
  const player = useMemo(() => new Player(), []);
  const root = useRef<HTMLElement>(null),
    wave = useRef<HTMLCanvasElement>(null),
    seek = useRef<HTMLInputElement>(null),
    time = useRef<HTMLSpanElement>(null);

  // The waveform, the clock and the cones move every frame, so they are drawn
  // straight to the page instead of through a render.
  const draw = () => {
    const canvas = wave.current!,
      at = player.position,
      w = canvas.clientWidth,
      h = canvas.clientHeight,
      dpr = Math.min(2, devicePixelRatio || 1),
      g = canvas.getContext('2d')!;
    if (canvas.width !== Math.round(w * dpr) || canvas.height !== Math.round(h * dpr)) {
      canvas.width = Math.round(w * dpr);
      canvas.height = Math.round(h * dpr);
    }
    g.setTransform(dpr, 0, 0, dpr, 0, 0);
    g.clearRect(0, 0, w, h);
    const all = PEAKS[player.track][player.side],
      bars = Math.min(all.length, Math.floor(w / 6)),
      ink = live.mode === 'dark' ? '255 243 220' : '23 17 14';
    for (let i = 0; i < bars; i++) {
      const loudest = Math.max(...all.slice(Math.floor((i * all.length) / bars), Math.floor(((i + 1) * all.length) / bars)));
      const bar = Math.min(h, Math.max(3, loudest * h * 1.25));
      g.fillStyle = `rgb(${ink} / ${i / bars < at / LENGTH ? 1 : 0.28})`;
      g.fillRect((i * w) / bars, (h - bar) / 2, w / bars - 2, bar);
    }
    time.current!.textContent = `${clock(at)} / ${clock(LENGTH)}`;
    seek.current!.value = String(at);
    seek.current!.setAttribute('aria-valuetext', `${Math.floor(at)} of ${LENGTH} seconds`);
  };
  useEffect(() => {
    player.onState = (playing, bad) => {
      setOn(playing);
      setFailed(bad);
      draw();
    };
    player.onFrame = () => {
      draw();
      if (!isStill())
        root.current!.querySelectorAll<HTMLElement>('.cone').forEach((c) => {
          c.style.transform = `scale(${1 + Math.min(0.13, live.push * 0.75)})`;
        });
    };
    const resized = new ResizeObserver(draw);
    resized.observe(wave.current!);
    onMode.add(draw);
    return () => {
      if (player.wanted) player.pause();
      resized.disconnect();
      onMode.delete(draw);
    };
    // The player lives as long as the page does, so this runs once.
    // oxlint-disable-next-line react-hooks/exhaustive-deps
  }, []);

  const pick = (s: (typeof SONGS)[number]) => {
    setSong(s);
    player.pick(s.id);
    draw();
  };
  const turn = (s: Side) => {
    setSide(s);
    player.turn(s);
    draw();
  };
  const builtIn = song === SONGS[0];
  return (
    <section
      ref={root}
      className="panel wall mint group/listen grid items-center gap-[clamp(32px,5vw,96px)] overflow-clip still:grid-cols-[minmax(0,0.86fr)_minmax(0,1fr)] still:max-lg:grid-cols-[1fr] ride:grid-cols-[minmax(0,1.12fr)_minmax(0,0.88fr)] ride:content-center ride:gap-y-[1.4svh] ride:pb-[5svh] ride:max-lg:grid-cols-[minmax(0,1fr)]"
      id="listen"
      data-wall="mint"
      data-path=".04,.965 .5,.965 @.cab"
      data-path-small="@.cab"
      data-side={side}
    >
      <Heading className="col-span-full ride:max-lg:order-[-2]">Same take. Rig *in.*</Heading>
      <Cab type={song.cab} />
      <div>
        <div className="songs" role="group" aria-label="Presets">
          {SONGS.map((s) => (
            <button key={s.id} type="button" className={SONG} aria-pressed={s === song} onClick={() => pick(s)}>
              <b className="font-display text-[clamp(38px,3.9vw,62px)]/[0.92] font-extrabold tracking-[-0.01em] whitespace-nowrap uppercase ride:text-[min(3.7vw,5.2svh)] ride:max-lg:text-[clamp(24px,4.4svh,44px)]">
                {s.name}
              </b>
              <small className="transform-[translateX(-10px)] font-talk text-[19px]/[1] font-medium opacity-0 [transition:opacity_0.2s,transform_0.4s_var(--out)] group-aria-pressed/song:transform-none group-aria-pressed/song:opacity-100 max-md:hidden">
                {s.text}
              </small>
            </button>
          ))}
        </div>
        <div className="relative mt-26 h-92 focus-within:outline-offset-4 focus-within:[outline:3px_solid_var(--fg)] ride:mt-[1.6svh] ride:h-[7svh]">
          <canvas ref={wave} className="block h-full w-full" aria-hidden="true" />
          <input
            ref={seek}
            className="absolute inset-0 m-0 h-full w-full cursor-pointer opacity-0"
            type="range"
            min="0"
            max={LENGTH}
            step="0.1"
            defaultValue="0"
            aria-label="Position"
            onInput={(e) => {
              player.seek(Number(e.currentTarget.value));
              draw();
            }}
          />
        </div>
        <div className="mt-22 flex flex-wrap items-center gap-20 ride:mt-[1.6svh]">
          <button
            type="button"
            className="grid size-76 place-items-center rounded-[50%] bg-fg text-bg [transition:scale_0.15s] active:[scale:0.94] ride:size-[clamp(52px,7svh,64px)]"
            aria-label={on ? 'Pause' : 'Play'}
            onClick={() => (player.wanted ? player.pause() : player.play())}
          >
            <svg className={`${GLYPH} [translate:2px_0] ${on ? 'opacity-0 [scale:0.25]' : ''}`} viewBox="0 0 24 24" fill="currentColor" aria-hidden="true">
              <path d="M6 4v16l14-8z" />
            </svg>
            <svg className={`${GLYPH} ${on ? '' : 'opacity-0 [scale:0.25]'}`} viewBox="0 0 24 24" fill="currentColor" aria-hidden="true">
              <path d="M6 4h4v16H6zM14 4h4v16h-4z" />
            </svg>
          </button>
          <span className="min-w-92 tabular-nums" ref={time}>
            0:00 / 0:18
          </span>
          <div
            className="relative ml-auto grid grid-cols-[1fr_1fr] rounded-[6px] bg-ink p-5 text-mint max-md:m-0 max-md:w-full before:absolute before:inset-y-5 before:left-5 before:w-[calc(50%-5px)] before:rounded-[3px] before:bg-mint before:content-[''] before:[transition:transform_0.5s_var(--out),background-color_0.2s] group-data-[side=rig]/listen:before:transform-[translateX(100%)] group-data-[side=rig]/listen:before:bg-yellow"
            role="group"
            aria-label="Compare"
          >
            <button type="button" className={SIDE} data-side="dry" aria-pressed={side === 'dry'} onClick={() => turn('dry')}>
              Dry guitar
            </button>
            <button type="button" className={SIDE} data-side="rig" aria-pressed={side === 'rig'} onClick={() => turn('rig')}>
              OpenRig
            </button>
          </div>
        </div>
        <p className="mt-16 min-h-44 font-semibold ride:mt-[0.3svh]">
          <a href={builtIn ? undefined : `presets/${song.id}.openrig`} download hidden={builtIn} className="inline-flex min-h-44 items-center gap-10">
            <DownArrow className="size-22" />
            <span>Get this preset</span>
          </a>
          <span hidden={!builtIn} className="inline-flex min-h-44 items-center">
            This one comes with OpenRig
          </span>
        </p>
        <p className="mt-14 font-semibold" role="status" hidden={!failed}>
          The clip didn’t load. Check your connection and press play again.
        </p>
        <p className="mt-12 max-w-[74ch] text-[15px]/[1.5] ride:mt-0 ride:max-w-none ride:text-[14px]/[1.4]">
          A real guitar recorded dry, then played through OpenRig. Amber Crunch comes with it. The rest are free to add. Both versions are set to the same
          loudness. Guitar from <a href="https://zenodo.org/records/14963133">Guitar-TECHS</a> (Pedroza, Abreu, Corey and Roman, ICASSP 2025), excerpted and
          faded, <a href="https://creativecommons.org/licenses/by/4.0/">CC BY 4.0</a>.
        </p>
      </div>
    </section>
  );
}
