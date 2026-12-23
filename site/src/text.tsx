import { Fragment, type CSSProperties } from 'react';
import gearList from './data/gear.json';

export interface Gear {
  type: string;
  category: string;
  group: string;
  name: string;
  description: string;
  basedOn: string; // the real product its circuit follows, or nothing
  wall: string; // the colour it hangs on in AllGear, far from its own
  width: number;
  height: number;
}
export const gear: Gear[] = gearList;
export const gearNamed = (type: string) => gear.find((g) => g.type === type)!;

/** CSS custom properties, which React's style type leaves out. */
export const vars = (o: Record<`--${string}`, string | number>) => o as CSSProperties;

/** Big words that rise out of their own line, one after another. *Starred* ones are in script. */
export function Heading({ children, className }: { children: string; className?: string }) {
  return (
    <h2 data-in="" className={className}>
      {children.split(' ').map((w, i) => (
        <Fragment key={i}>
          <span className="w" style={vars({ '--i': i })}>
            <span>{w.startsWith('*') ? <em>{w.slice(1, -1)}</em> : w}</span>
          </span>{' '}
        </Fragment>
      ))}
    </h2>
  );
}

/** A sentence that arrives a word at a time. */
export function Say({ children, name, className = '' }: { children: string; name?: string; className?: string }) {
  return (
    <p className={`say ${className}`} data-name={name}>
      {children
        .split(' ')
        .flatMap((w, i) => [
          ' ',
          <span key={i} className="sw" style={vars({ '--i': i })}>
            {w}
          </span>,
        ])
        .slice(1)}
    </p>
  );
}

/** A label that rolls over to a copy of itself on hover. */
export const Roll = ({ children }: { children: string }) => (
  <span className="block h-[1.2em] overflow-hidden leading-[1.2]">
    <span
      data-t={children}
      className="block [transition:transform_0.45s_var(--out)] after:block after:content-[attr(data-t)] [:is(a,button):is(:hover,:focus-visible)>*>&]:transform-[translateY(-50%)]"
    >
      {children}
    </span>
  </span>
);

export const pictureOf = (type: string) => `gear/${type.replace('.', '_')}.webp`;
export const smallPictureOf = (type: string) => pictureOf(type).replace('gear/', 'gear/small/');
export function Picture({ of, eager = false, className, style }: { of: string; eager?: boolean; className?: string; style?: CSSProperties }) {
  const { width, height } = gearNamed(of);
  return <img src={pictureOf(of)} width={width} height={height} alt="" loading={eager ? undefined : 'lazy'} className={className} style={style} />;
}

export const DownArrow = ({ className }: { className: string }) => (
  <svg
    className={className}
    viewBox="0 0 24 24"
    fill="none"
    stroke="currentColor"
    strokeWidth="2.5"
    strokeLinecap="round"
    strokeLinejoin="round"
    aria-hidden="true"
  >
    <path d="M12 3v14m-6.5-6L12 17.5 18.5 11M4 21.5h16" />
  </svg>
);

export const BUTTON =
  'relative inline-flex min-h-54 items-center overflow-hidden rounded-[4px] bg-fg px-26 font-display text-[21px]/[1] font-bold tracking-[0.02em] text-bg uppercase no-underline [transition:scale_0.15s] active:[scale:0.96]';

export const GITHUB = 'https://github.com/naveenkash/openrig';
export const RELEASE = `${GITHUB}/releases/latest`;
