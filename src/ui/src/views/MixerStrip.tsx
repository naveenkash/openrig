// One strip of the mixer: its fader, meter, buttons and inserts.
import { stripBtnClass } from '../ui/classes';
import { useRef, useState, type ReactNode } from 'react';
import type { GearInfo, NodeInfo, ParamInfo, ZoneInfo } from '../bridge/types';
import { ContextMenu, type MenuItem } from '../components/ContextMenu';
import { Fader, FADER_CAP } from '../components/Fader';
import { Knob } from '../components/Knob';
import { Led } from '../components/Controls';
import { formatValue, toNormalised } from '../components/paramMath';
import { zoneAccepts } from '../bridge/slots';
import { currentDrag, markDropped, useDrag } from '../state/dnd';
import { useMeter } from '../state/meters';
import { useRig } from '../state/rig';

const FADER_HEIGHT = 188;

type Tone = 'main' | 'branch' | 'di' | 'master' | 'mic' | 'room';

interface StripProps {
  tone: Tone;
  title: string;
  subtitle: string;
  onTitle?: () => void;
  inserts?: ZoneInfo;
  pan?: ParamInfo;
  panLabel?: string;
  solo?: ParamInfo;
  mute?: ParamInfo;
  invert?: ParamInfo;
  level?: ParamInfo;
  onLevel?: (v: number) => void;
  onGesture?: (begin: boolean) => void;
  set: (id: string) => (v: number) => void;
  meter?: MeterSource;
  children?: ReactNode;
}

export function Strip({
  tone,
  title,
  subtitle,
  onTitle,
  inserts,
  pan,
  panLabel,
  solo,
  mute,
  invert,
  level,
  onLevel,
  onGesture,
  set,
  meter,
  children,
}: StripProps) {
  if (!level) return null;
  const muted = (mute?.value ?? 0) >= 0.5;
  const soloed = (solo?.value ?? 0) >= 0.5;
  return (
    <div
      data-strip
      className={`strip group/strip [--tone:var(--path)] w-104 flex flex-col items-center gap-11 px-8 pt-12 pb-10 relative [border-left:1px_solid_rgba(0,0,0,0.75)] [box-shadow:inset_1px_0_0_rgba(255,255,255,0.06)] [&&&]:first:[border-left:0] first:[box-shadow:none] before:content-[''] before:absolute before:left-12 before:right-12 before:top-0 before:h-3 before:[border-radius:0_0_3px_3px] before:[background:var(--tone)] before:[box-shadow:0_0_8px_var(--tone)] [&.is-branch]:[--tone:var(--branch)] [&.is-di]:[--tone:var(--di)] [&.is-master]:[--tone:#d9dde3] [&.is-master]:ml-6 [&.is-master]:[border-left:2px_solid_rgba(0,0,0,0.8)] w-106 [&&]:gap-10 [&.is-mic]:[--tone:#e6a94a] [&.is-room]:[--tone:#6fc7a1] [&&]:[&.is-master]:[--tone:#d9dde3] [&&]:[&.is-master]:ml-0 [&&]:[&.is-master]:[border-left:0] is-${tone} ${muted ? 'is-muted' : ''} ${soloed ? 'is-soloed' : ''}`}
    >
      <button
        type="button"
        className="w-full [box-sizing:border-box] px-6 pt-4 pb-5 rounded-[3px] text-center flex flex-col gap-1 [background:linear-gradient(#f1ead8,#ddd3bb)] text-[#2a2418] [box-shadow:0_1px_2px_rgba(0,0,0,0.7),inset_0_-1px_0_rgba(0,0,0,0.15)] border-0 [font:inherit] cursor-default enabled:cursor-pointer enabled:hover:[background:linear-gradient(#fbf5e6,#e6dcc4)] group-[.is-soloed]/strip:[box-shadow:0_1px_2px_rgba(0,0,0,0.7),0_0_0_1.5px_#f2c14e,0_0_12px_rgba(242,193,78,0.45)] group-[.is-muted]/strip:[filter:saturate(0.4)_brightness(0.8)]"
        onClick={onTitle}
        disabled={!onTitle}
        title={onTitle ? `Open ${title} in the cab room` : undefined}
      >
        <span className="font-display text-[15px] font-extrabold tracking-[0.05em] uppercase leading-[1.05]">{title}</span>
        <span className="truncate text-[10px] font-semibold text-[#6a604c]" title={subtitle}>
          {subtitle}
        </span>
      </button>
      <div className="flex flex-col items-center gap-10 w-full">
        {inserts && <InsertSlots zone={inserts} />}
        {children}
      </div>
      {/* Everything from the pan down lines up across the console. */}
      <div className="mt-auto flex flex-col items-center gap-10">
        {pan ? <Knob param={pan} onChange={set(pan.id)} look="chrome" size={38} label={panLabel ?? 'Pan'} /> : <div className="h-58" />}
        <div className="flex gap-4">
          <StripButton kind="solo" label="S" title={`Solo ${title}`} param={solo} set={set} />
          <StripButton kind="mute" label="M" title={`Mute ${title}`} param={mute} set={set} />
          <StripButton kind="invert" label="Ø" title={`Invert ${title}'s polarity`} param={invert} set={set} />
        </div>
        <div className="flex items-start gap-5">
          <Fader label={`${title} level`} param={level} onChange={onLevel ?? set(level.id)} onGesture={onGesture} height={FADER_HEIGHT} />
          <StripMeter which={meter} scale={level} />
        </div>
        <div className="min-w-64 py-3 px-6 rounded-[3px] text-center font-display text-[13px] font-bold tabular-nums text-[#ffcf6b] bg-[#0b0b0c] [box-shadow:var(--recess)] [text-shadow:0_0_6px_rgba(255,190,70,0.45)]">
          {level.value <= level.min ? '−∞ dB' : formatValue(level, level.value)}
        </div>
      </div>
    </div>
  );
}

function StripButton({
  kind,
  label,
  title,
  param,
  set,
}: {
  kind: 'solo' | 'mute' | 'invert';
  label: string;
  title: string;
  param?: ParamInfo;
  set: (id: string) => (v: number) => void;
}) {
  if (!param) return <span className={`${stripBtnClass} is-blank`} aria-hidden="true" />;
  const on = param.value >= 0.5;
  return (
    <button
      type="button"
      className={`${stripBtnClass} is-${kind} ${on ? 'is-on' : ''}`}
      aria-pressed={on}
      aria-label={title}
      title={title}
      onClick={() => set(param.id)(on ? 0 : 1)}
    >
      {label}
    </button>
  );
}

// A post-fader peak meter beside the fader, on the fader's own scale so
// the cap and the meter read the same dB. Falls back slowly, like a
// console's ballistics.
type MeterSource = number | 'out' | { cab: number; channel: 0 | 1 | 2 };

function StripMeter({ which, scale }: { which?: MeterSource; scale: ParamInfo }) {
  const meters = useMeter((m) => m); // all of it: the fall-back needs every update
  const shown = useRef<number[]>([0, 0]);
  // Mic and room channels play as one IR; the engine measures each one's
  // own signal for its meter.
  const raw =
    which === undefined
      ? [0]
      : which === 'out'
        ? meters.out
        : typeof which === 'number'
          ? [meters.mixer?.[which] ?? 0]
          : [meters.cabs?.[String(which.cab)]?.[which.channel] ?? 0];
  const levels = raw.map((v, i) => {
    const held = Math.max(v, (shown.current[i] ?? 0) * 0.82);
    shown.current[i] = held;
    return held;
  });
  const travel = FADER_HEIGHT - FADER_CAP;
  const fill = (v: number) => {
    if (v <= 1e-5) return 0;
    const db = 20 * Math.log10(v);
    return Math.max(0, Math.min(1, toNormalised(scale, Math.max(scale.min, Math.min(scale.max, db)))));
  };
  return (
    <div
      className={`flex gap-2 [box-sizing:border-box] [&.is-dark]:opacity-45 ${which === undefined ? 'is-dark' : ''}`}
      style={{ height: FADER_HEIGHT, paddingTop: FADER_CAP / 2, paddingBottom: FADER_CAP / 2 }}
      aria-hidden="true"
    >
      {levels.map((v, i) => (
        <div
          key={i}
          className="relative w-6 rounded-[2px] overflow-hidden bg-[#060607] [box-shadow:inset_0_1px_2px_rgba(0,0,0,0.95),0_1px_0_rgba(255,255,255,0.07)] after:content-[''] after:absolute after:inset-0 after:pointer-events-none after:[background:repeating-linear-gradient(transparent_0_2px,rgba(0,0,0,0.55)_2px_3px)]"
          style={{ height: travel }}
        >
          <div
            className="absolute inset-0 [background:linear-gradient(to_top,#1fae55_0%,#3fd474_62%,#f2c14e_78%,#ff8a3c_88%,#ff3b2f_100%)] [box-shadow:0_0_6px_rgba(80,230,130,0.35)]"
            style={{ clipPath: `inset(${(1 - fill(v)) * 100}% 0 0 0)` }}
          />
          {v >= 1 && <div className="absolute left-0 right-0 top-0 h-4 bg-[#ff3b2f] [box-shadow:0_0_6px_#ff3b2f]" />}
        </div>
      ))}
    </div>
  );
}

// A strip's insert slots: the zone's units in order, then empty slots up to
// its capacity. Drop gear on a slot to add or swap; click a unit to open it.
function InsertSlots({ zone }: { zone: ZoneInfo }) {
  const rig = useRig();
  const drag = useDrag();
  const [over, setOver] = useState<number | null>(null);
  const [menu, setMenu] = useState<{ x: number; y: number; items: MenuItem[] } | null>(null);
  const units = zone.nodes.map((id) => rig.node(id)).filter((n): n is NodeInfo => !!n);
  const full = units.length >= zone.capacity;
  const canTake = !!drag && zoneAccepts(zone, drag.category);

  const drop = (unit?: NodeInfo) => {
    const item = currentDrag();
    setOver(null);
    if (!item || !zoneAccepts(zone, item.category)) return;
    if (item.kind === 'gear') {
      if (unit) {
        markDropped();
        void rig.replaceGear(unit.id, item.type);
      } else if (!full) {
        markDropped();
        void rig.addGear(zone.id, item.type);
      }
    } else if (item.fromZone === zone.id || !full) {
      markDropped();
      void rig.moveGear(item.id, zone.id, unit ? zone.nodes.indexOf(unit.id) : undefined);
    }
  };

  const pick = (e: React.MouseEvent, unit?: NodeInfo) => {
    const r = (e.currentTarget as HTMLElement).getBoundingClientRect();
    const racks = rig.gear.filter((g: GearInfo) => g.category === 'rack');
    const items: MenuItem[] = unit
      ? [
          { label: 'Open', action: () => rig.select({ kind: 'node', id: unit.id }) },
          { label: unit.bypass ? 'Turn on' : 'Bypass', action: () => rig.setBypass(unit.id, !unit.bypass) },
          ...racks.filter((g) => g.type !== unit.type).map((g) => ({ label: `Swap for ${g.name}`, action: () => void rig.replaceGear(unit.id, g.type) })),
          { label: 'Remove', danger: true, action: () => void rig.removeGear(unit.id) },
        ]
      : racks.map((g) => ({ label: g.name, action: () => void rig.addGear(zone.id, g.type) }));
    setMenu({ x: r.left, y: r.bottom + 4, items });
  };

  const slots = Array.from({ length: zone.capacity }, (_, i) => units[i]);
  return (
    <div className="flex flex-col gap-3 w-full" role="list" aria-label={`${zone.label} inserts`}>
      {slots.map((unit, i) => (
        <div
          key={unit ? unit.id : `empty-${i}`}
          role="listitem"
          className={`group/insert relative h-22 flex items-stretch rounded-[3px] overflow-hidden [background:linear-gradient(#41454c,#2a2d32)] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.16),0_1px_2px_rgba(0,0,0,0.8),0_0_0_1px_#050505] [&.is-empty]:[background:rgba(0,0,0,0.32)] [&.is-empty]:[box-shadow:inset_0_1px_3px_rgba(0,0,0,0.85),0_1px_0_rgba(255,255,255,0.05)] [&&]:[&.is-armed]:[box-shadow:inset_0_0_0_1px_rgba(255,255,255,0.5),0_1px_0_rgba(255,255,255,0.05)] [&&]:[&.is-over]:[box-shadow:inset_0_0_0_1.5px_#fff,0_0_10px_rgba(255,255,255,0.55)] ${unit ? '' : 'is-empty'} ${unit?.bypass ? 'is-bypassed' : ''} ${canTake && over === i ? 'is-over' : ''} ${canTake && (unit || !full) ? 'is-armed' : ''}`}
          onDragOver={(e) => {
            if (!canTake || (!unit && full)) return;
            e.preventDefault();
            setOver(i);
          }}
          onDragLeave={() => setOver((o) => (o === i ? null : o))}
          onDrop={(e) => {
            e.preventDefault();
            drop(unit);
          }}
        >
          {unit ? (
            <>
              <button
                type="button"
                className="w-18 flex-none grid place-items-center p-0 border-0 cursor-pointer [background:linear-gradient(90deg,rgba(0,0,0,0.35),rgba(0,0,0,0.15))] [border-right:1px_solid_rgba(0,0,0,0.6)]"
                aria-label={`${unit.name} on/off`}
                title={unit.bypass ? `${unit.name} is bypassed. Click to switch it on` : `${unit.name} is on. Click to bypass it`}
                aria-pressed={!unit.bypass}
                onClick={() => rig.setBypass(unit.id, !unit.bypass)}
              >
                <Led on={!unit.bypass} color="blue" size={6} />
              </button>
              <button
                type="button"
                className="[&&]:group-[.is-bypassed]/insert:text-[#6e747d] truncate flex-1 min-w-0 py-0 px-5 border-0 [background:none] cursor-pointer text-left font-display text-[10px] font-bold tracking-[0.04em] uppercase text-[#dfe3e8] [text-shadow:0_1px_0_rgba(0,0,0,0.8)] hover:text-white"
                title={`${unit.name}: click to open, right-click for more`}
                onClick={() => rig.select({ kind: 'node', id: unit.id })}
                onContextMenu={(e) => {
                  e.preventDefault();
                  pick(e, unit);
                }}
              >
                {unit.name}
              </button>
            </>
          ) : (
            <button
              type="button"
              className="flex-1 border-0 [background:none] cursor-pointer text-[#5b616b] text-[15px] leading-none hover:enabled:text-[#e8e2d4] disabled:cursor-default"
              aria-label={`Add an insert to ${zone.label}`}
              title={full ? 'No free insert slots' : 'Add a rack effect to this channel'}
              onClick={(e) => pick(e)}
              disabled={full}
            >
              +
            </button>
          )}
        </div>
      ))}
      {menu && <ContextMenu x={menu.x} y={menu.y} items={menu.items} onClose={() => setMenu(null)} />}
    </div>
  );
}
