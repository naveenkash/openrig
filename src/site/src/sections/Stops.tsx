import { useState } from 'react';
import { live, type PartName, type Wall } from '../engine/live';
import { Picture, Say, vars } from '../text';

interface Stop {
  name: string;
  part?: PartName;
  gear: string;
  wall: Wall;
  where: string;
  text: string;
  layout?: 'side' | 'wide';
  led?: [number, number]; // where the lamp is in the picture, in %
  width: string;
  phoneWidth: string;
  big: string;
  phoneBig: string;
}
const PEDAL = { width: 'min(24vw, 35svh)', phoneWidth: 'min(54vw, 28svh)' };
const STOPS: Stop[] = [
  {
    name: 'Compressor',
    part: 'Compressor',
    gear: 'compressor',
    wall: 'yellow',
    where: 'First in line',
    text: 'Evens out your picking, so quiet notes hold up next to loud ones.',
    led: [50, 69.3],
    ...PEDAL,
    big: '20.2vw',
    phoneBig: '19vw',
  },
  {
    name: 'Overdrive',
    part: 'Overdrive',
    gear: 'overdrive',
    wall: 'blue',
    where: 'Then some dirt',
    text: 'Pushes the front of the amp. Stack it, or stomp it off for the verse.',
    led: [50, 69.3],
    ...PEDAL,
    big: '25vw',
    phoneBig: '22vw',
  },
  {
    name: 'Amberline',
    part: 'Amberline',
    gear: 'amp.amberline',
    wall: 'red',
    where: 'Into the amp',
    text: 'Mid-rich crunch that cleans up when you roll back your guitar’s volume.',
    layout: 'wide',
    ...PEDAL,
    width: 'min(78vw, 120svh)',
    big: '24.5vw',
    phoneBig: '23vw',
  },
  {
    name: 'Delay',
    part: 'Delay',
    gear: 'delay',
    wall: 'mint',
    where: 'Round the loop',
    text: 'Effects can sit after the preamp, in the amp’s own loop, so the echoes stay clear.',
    layout: 'side',
    led: [49.8, 75.8],
    ...PEDAL,
    width: 'min(29vw, 44svh)',
    big: '44vw',
    phoneBig: '40vw',
  },
  {
    name: '4x12',
    gear: 'cab.vintage412',
    wall: 'violet',
    where: 'And out loud',
    text: 'Drag two microphones over the speakers, then pick one of eight rooms to stand it in.',
    layout: 'side',
    width: 'min(44vw, 74svh)',
    phoneWidth: 'min(80vw, 46svh)',
    big: '40vw',
    phoneBig: '44vw',
  },
];

// Short names get the gear beside them, long ones run behind it, and the amp takes the whole width.
const LAYOUTS = {
  middle: {
    piece: 'max-lg:w-[var(--mw)] ride:max-md:w-[min(52vw,25svh)] ride:short:w-[40svh]',
    where: '',
    say: '',
    text: 'max-w-[21ch] max-md:max-w-[32ch] ride:short:max-w-[36ch]',
  },
  side: {
    piece: 'max-lg:w-[var(--mw)] lg:left-[66%] ride:short:w-[40svh]',
    where: 'lg:top-[calc(92px+min(var(--big),36svh)*0.86)] lg:bottom-auto',
    say: 'lg:right-auto lg:left-pad',
    text: 'max-w-[21ch] max-md:max-w-[32ch] lg:max-w-[27ch] ride:short:max-lg:max-w-[36ch]',
  },
  wide: {
    piece: 'max-lg:w-[96vw] ride:short:w-[44vw]',
    where: '',
    say: '',
    text: 'max-w-[27ch] ride:short:max-w-[36ch]',
  },
};
const PIECE =
  'piece absolute top-[54%] left-1/2 w-[var(--w)] [translate:-50%_-50%] will-change-transform max-lg:top-[48%] ride:max-md:top-[44%] ride:short:top-[55%] ride:short:left-[76%] ride:transform-[translate3d(calc(var(--d,0)*7vw),0,0)_rotate(calc(var(--d,0)*5deg))]';
const PHOTO = 'w-full [filter:drop-shadow(0_30px_24px_rgb(0_0_0/0.34))] [transition:scale_0.25s_var(--out)] [button:active>&]:[scale:0.985]';

function StopPanel({ stop: s }: { stop: Stop }) {
  const [on, setOn] = useState(true),
    look = LAYOUTS[s.layout ?? 'middle'];
  const press = () => {
    live.parts[s.part!] = on ? 0 : 1; // the light in the cable changes with it
    setOn(!on);
  };
  const tip = on
    ? 'Press it to switch it off'
    : s.part === 'Amberline'
      ? 'Off, so nothing gets past it. Press again'
      : 'Off. Watch the cable, then press again';
  return (
    <section
      className={`panel wall stop ${s.wall} still:min-h-svh still:pt-92 still:pb-48 still:max-md:pb-32 ride:h-svh`}
      data-wall={s.wall}
      data-path={s.part ? '@.piece 1,.745' : '@.piece'}
      style={vars({ '--w': s.width, '--mob': s.phoneBig, '--big': s.big, '--mw': s.phoneWidth })}
    >
      <h3 className="font-display text-[min(var(--big),36svh)]/[0.8] font-extrabold tracking-[-0.02em] whitespace-nowrap uppercase max-lg:text-[length:var(--mob)] ride:max-lg:text-[min(var(--mob),19svh)] ride:short:text-[min(var(--big),27svh,11vw)]">
        {s.name}
      </h3>
      <div
        className={`absolute bottom-44 left-pad font-script text-[clamp(44px,5vw,80px)]/[1] font-normal max-lg:bottom-104 max-md:bottom-158 ride:short:hidden ride:transform-[translateY(16px)] ride:opacity-0 ride:[transition:opacity_0.4s,transform_0.9s_var(--out)] ride:here:transform-none ride:here:opacity-100 ${look.where}`}
      >
        {s.where}
      </div>
      {s.part ? (
        <button type="button" className={`group/piece ${PIECE} ${look.piece}`} aria-pressed={on} aria-label={`${s.name} ${on ? 'on' : 'off'}`} onClick={press}>
          <Picture of={s.gear} eager className={PHOTO} />
          {s.led ? (
            // a dead lamp laid over the lit one in the picture
            <i
              className="absolute top-[var(--y)] left-[var(--x)] aspect-square w-[7.5%] rounded-[50%] opacity-0 [translate:-50%_-50%] [background:radial-gradient(circle_at_40%_35%,#7a3a32,#35100c_62%,#1b0907)] [transition:opacity_0.25s] group-aria-[pressed=false]/piece:opacity-100"
              style={vars({ '--x': `${s.led[0]}%`, '--y': `${s.led[1]}%` })}
            />
          ) : (
            <img
              src="gear/amberline_off.webp"
              width="1500"
              height="447"
              alt=""
              className="absolute inset-0 w-full opacity-0 [transition:opacity_0.35s] group-aria-[pressed=false]/piece:opacity-100 [button:active>&]:[scale:0.985]"
            />
          )}
        </button>
      ) : (
        <div className={`${PIECE} ${look.piece}`}>
          <Picture of={s.gear} eager className={PHOTO} />
        </div>
      )}
      <div
        className={`absolute right-pad bottom-44 [--wait:120ms] max-md:bottom-20 max-md:left-pad ride:short:right-auto ride:short:bottom-18 ride:short:left-pad ${look.say}`}
      >
        <Say className={`text-[clamp(22px,min(2.35vw,4.2svh),38px)]/[1.12] max-md:text-[21px] ride:short:text-[18px] ${look.text}`}>{s.text}</Say>
        {s.part && (
          <small className="halo mt-10 block min-h-[1.5em] text-[16px]/[1.5] ride:transform-[translateY(16px)] ride:opacity-0 ride:[transition:opacity_0.4s,transform_0.9s_var(--out)] ride:here:transform-none ride:here:opacity-100 ride:here:[transition-delay:0.5s]">
            {tip}
          </small>
        )}
      </div>
    </section>
  );
}

export const Stops = () => STOPS.map((s) => <StopPanel key={s.name} stop={s} />);
