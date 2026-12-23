import { gearNamed, Heading, Picture, vars, type Gear } from '../text';
import { SeeAll, type Kind, type Spot } from './AllGear';

// The ones on show as the page goes by. The rest are a press away, in AllGear.
const PEDALS = ['compressor', 'overdrive', 'drive.gold', 'fuzz.wall', 'wah', 'chorus.analog', 'vibe', 'delay', 'echo.reel', 'spring'];
const CABS = ['cab.tweed112', 'cab.chime212', 'cab.vintage412', 'cab.bass810', 'cab.slant412', 'cab.horn118'];
const RACK = [
  'rack.fet',
  'rack.opto',
  'rack.programeq',
  'rack.filter',
  'rack.phaser',
  'rack.tapeecho',
  'rack.plate',
  'rack.shimmer',
  'rack.pitch',
  'rack.graindelay',
  'rack.stutter',
  'rack.cassette',
];

type See = { onSee: (spot: Spot) => void };

const Label = ({ of }: { of: Gear }) => (
  <>
    <b className="block font-display text-[25px]/[1] font-bold ride:text-[20px]">{of.name}</b>
    <span className="mt-7 block text-[15px]/[1.4] opacity-80 ride:text-[14px]/[1.3] ride:snug:hidden">{of.description}</span>
  </>
);

// Some of a kind on one shelf, each at its size next to the others.
function Shelf({ title, kind, on, onSee }: { title: string; kind: Kind; on: string[] } & See) {
  const items = on.map(gearNamed),
    tallest = Math.max(...items.map((g) => g.height));
  return (
    <section className="panel wall silver px-0 ride:justify-center" data-wall="silver" data-path="=.shelf__piece">
      <Heading className="mx-pad">{title}</Heading>
      <SeeAll kind={kind} onSee={onSee} className="mx-pad mt-28 self-start ride:mt-[2.4svh]" />
      <ul
        className="mt-[clamp(30px,4vw,60px)] flex overflow-x-auto px-[calc(var(--spacing-pad)-10px)] [scrollbar-width:none] ride:mt-[2svh] ride:w-max ride:cursor-grab ride:overflow-visible ride:will-change-transform"
        data-in=""
        data-slide=""
      >
        {items.map((g, i) => (
          <li
            key={g.type}
            className="w-min flex-none ride:transform-[translateY(36px)] ride:opacity-0 ride:shown:transform-none ride:shown:opacity-100 ride:shown:[transition:transform_1.1s_var(--out)_calc(var(--i)*55ms),opacity_0.6s_calc(var(--i)*55ms)]"
            style={vars({ '--i': Math.min(i, 10), '--tall': (g.height / tallest).toFixed(3) })}
          >
            <div className="shelf__piece flex h-[46svh] items-end border-b-5 border-b-rubber px-10 ride:border-b-0">
              <Picture of={g.type} className="h-[calc(var(--tall)*100%)] w-auto max-w-none select-none [-webkit-user-drag:none]" />
            </div>
            <div className="px-12 pt-22">
              <Label of={g} />
            </div>
          </li>
        ))}
      </ul>
    </section>
  );
}

export const Pedals = ({ onSee }: See) => <Shelf title="Fifty-four to *stomp* on" kind="stomp" on={PEDALS} onSee={onSee} />;
export const Cabs = ({ onSee }: See) => <Shelf title="Twenty-nine to *stand* by" kind="cab" on={CABS} onSee={onSee} />;

export const Rack = ({ onSee }: See) => (
  <section className="panel wall ink px-0 ride:justify-center ride:pb-[3svh]" data-wall="ink" data-path=".2,.6 1,.6" data-path-small=".3,.6 .96,.9">
    <Heading className="mx-pad">Thirty-nine in the *rack*</Heading>
    <p className="say mx-pad mt-28 ride:mt-[1.4svh] ride:max-w-[70ch] ride:text-[clamp(18px,2.6svh,25px)]">
      Compressors, echoes, reverbs, and a few machines that chop your playing up.
    </p>
    <SeeAll kind="rack" onSee={onSee} className="mx-pad mt-24 self-start ride:mt-[2.4svh]" />
    <ul
      className="mt-[clamp(44px,6vw,90px)] flex gap-10 overflow-x-auto px-pad [scrollbar-width:none] ride:mt-[2.6svh] ride:w-max ride:cursor-grab ride:overflow-visible ride:will-change-transform"
      data-slide=""
      aria-label="Studio rack units"
    >
      {RACK.map(gearNamed).map((g) => (
        <li key={g.type} className="w-[clamp(180px,17vw,250px)] flex-none ride:w-[min(17vw,17svh)] ride:min-w-118">
          <Picture of={g.type} className="w-full select-none [-webkit-user-drag:none]" />
          <div className="px-4 pt-16 ride:pt-[1.6svh]">
            <Label of={g} />
          </div>
        </li>
      ))}
    </ul>
  </section>
);
