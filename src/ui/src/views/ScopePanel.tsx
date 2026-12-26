// The scope: a small window over the app that shows the guitar going in and the
// sound coming out, as a wave or as a spectrum. The rest of the app stays in
// use under it, so a knob can be turned while watching. Drag it by its top.
import { frameClass, iconBtnClass, segBtnClass, segClass } from '../ui/classes';
import { useEffect, useRef, useState, type PointerEvent } from 'react';
import { backend } from '../bridge/backend';
import { CloseIcon } from '../components/icons';
import { useMeter } from '../state/meters';
import { setScopeOpen, useScopeOpen } from '../state/scope';
import { useSetting } from '../state/settings';
import { freshMemory, GUITAR, paintScope, SOUND } from './scopePaint';

type View = 'wave' | 'spectrum';
interface Place {
  x: number;
  y: number;
}

// As tall as the chain, so it opens over that and leaves the gear in view.
const WIDTH = 600;
const SCREEN = { width: 584, height: 150 };
const BAR = 48; // the Bottom Bar's height, which stays clear
const TIMES = [10, 25, 50];

export function ScopePanel() {
  return useScopeOpen() ? <Panel /> : null;
}

// Where it was last dragged to, kept until the app closes.
let lastPlace: Place | null = null;

function usePlace() {
  const panel = useRef<HTMLElement>(null);
  const [place, setPlace] = useState(lastPlace);
  const grip = useRef<Place | null>(null);
  const moveTo = (to: Place) => {
    const box = panel.current!.getBoundingClientRect();
    const inside = (v: number, most: number) => Math.max(0, Math.min(v, most));
    lastPlace = { x: inside(to.x, window.innerWidth - box.width), y: inside(to.y, window.innerHeight - BAR - box.height) };
    setPlace(lastPlace);
  };
  useEffect(() => {
    const stayInside = () => lastPlace && moveTo(lastPlace);
    stayInside();
    window.addEventListener('resize', stayInside);
    return () => window.removeEventListener('resize', stayInside);
  }, []);
  const drag = {
    onPointerDown: (e: PointerEvent<HTMLElement>) => {
      if (e.button !== 0 || (e.target as Element).closest('button')) return;
      const box = panel.current!.getBoundingClientRect();
      grip.current = { x: e.clientX - box.x, y: e.clientY - box.y };
      e.currentTarget.setPointerCapture(e.pointerId);
    },
    onPointerMove: (e: PointerEvent<HTMLElement>) => {
      if (grip.current) moveTo({ x: e.clientX - grip.current.x, y: e.clientY - grip.current.y });
    },
    onLostPointerCapture: () => {
      grip.current = null;
    },
  };
  return { panel, place, drag };
}

function Panel() {
  const [view, setView] = useSetting<View>('scopeView', 'wave');
  const [ms, setMs] = useSetting('scopeMs', 25);
  const { panel, place, drag } = usePlace();
  useEffect(() => void backend.invoke('setScope', { view, ms }), [view, ms]);
  useEffect(() => {
    panel.current?.focus(); // so Escape closes it
    return () => void backend.invoke('setScope', { view: 'off' });
  }, [panel]);
  return (
    <section
      ref={panel}
      aria-label="Scope"
      tabIndex={-1}
      className="fixed z-50 [outline:none] rounded-[10px] overflow-hidden [background:linear-gradient(#202227,#18191d)] [box-shadow:0_0_0_1px_#000,inset_0_1px_0_rgba(255,255,255,0.07),0_18px_50px_rgba(0,0,0,0.7)] [animation:rise-in_0.2s_var(--ease-out)] motion-reduce:[animation:none]"
      style={{ width: WIDTH, ...(place ? { left: place.x, top: place.y } : { right: 268, bottom: 54 }) }}
      onKeyDown={(e) => e.key === 'Escape' && setScopeOpen(false)}
    >
      <header
        className={`${frameClass} flex items-center gap-10 h-38 pr-6 pl-12 cursor-grab active:cursor-grabbing [touch-action:none] [border-bottom:1px_solid_#000] [box-shadow:var(--bevel)]`}
        {...drag}
      >
        <h2 className="m-0 font-display font-bold text-[15px] tracking-[0.08em] uppercase">Scope</h2>
        <Choice
          label="Scope view"
          options={[
            ['wave', 'Wave', 'Wave: the shape of the sound, moment by moment'],
            ['spectrum', 'Spectrum', 'Spectrum: how much bass, middle and treble there is'],
          ]}
          value={view}
          onChange={setView}
        />
        {view === 'wave' && (
          <Choice label="Time shown" options={TIMES.map((t) => [t, `${t} ms`, `Show ${t} thousandths of a second`])} value={ms} onChange={setMs} />
        )}
        <span className="ml-auto flex gap-10 text-[11.5px] text-muted">
          <Key colour={GUITAR} name="Guitar" tip="Your guitar, as it comes in" />
          <Key colour={SOUND} name="Sound" tip="What OpenRig sends out" />
        </span>
        <button type="button" className={iconBtnClass} aria-label="Close the scope" title="Close the scope (Esc)" onClick={() => setScopeOpen(false)}>
          <CloseIcon />
        </button>
      </header>
      <div className="p-8">
        <Screen view={view} />
      </div>
    </section>
  );
}

function Choice<T extends string | number>({
  label,
  options,
  value,
  onChange,
}: {
  label: string;
  options: [T, string, string][];
  value: T;
  onChange: (value: T) => void;
}) {
  return (
    <div className={`${segClass} is-inline`} role="radiogroup" aria-label={label}>
      {options.map(([id, name, tip]) => (
        <button
          key={id}
          type="button"
          role="radio"
          aria-checked={id === value}
          className={`${segBtnClass} ${id === value ? 'is-on' : ''} whitespace-nowrap`}
          title={tip}
          onClick={() => onChange(id)}
        >
          {name}
        </button>
      ))}
    </div>
  );
}

function Key({ colour, name, tip }: { colour: string; name: string; tip: string }) {
  return (
    <span className="flex items-center gap-5" title={tip}>
      <span className="w-10 h-3 rounded-[2px]" style={{ background: colour }} aria-hidden="true" />
      {name}
    </span>
  );
}

function Screen({ view }: { view: View }) {
  const canvas = useRef<HTMLCanvasElement>(null);
  const memory = useRef(freshMemory());
  const reading = useMeter((m) => m.scope);
  const running = reading?.running ?? true;
  useEffect(() => {
    const ctx = canvas.current?.getContext('2d');
    if (!ctx) return;
    const sharpness = window.devicePixelRatio || 1;
    ctx.canvas.width = SCREEN.width * sharpness;
    ctx.canvas.height = SCREEN.height * sharpness;
    ctx.scale(sharpness, sharpness);
    paintScope(ctx, SCREEN.width, SCREEN.height, reading, memory.current);
  }, [reading]);
  return (
    <div className="relative rounded-[6px] overflow-hidden [background:var(--well)] [box-shadow:var(--recess)]" style={SCREEN}>
      <canvas
        ref={canvas}
        className={`block size-full ${running ? '' : 'opacity-25'}`}
        role="img"
        aria-label={view === 'wave' ? 'The guitar and the sound as waves' : 'The spectrum of the guitar and of the sound'}
      />
      {!running && <p className="absolute inset-0 m-0 grid place-items-center text-muted text-[13px]">No audio is running</p>}
    </div>
  );
}
