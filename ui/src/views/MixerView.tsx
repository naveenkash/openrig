// The mixer (F3, F3b, F18), laid out like the reference app's: the cab room's
// channels for the cab on the selected tab (Mic 1, Mic 2, Room), then a bus
// strip per amp branch with its rack inserts, the DI with its inserts, and
// the master with its inserts and output meter. Every strip has solo, mute
// and polarity; insert slots take gear dropped from the browser.
import { useRef, useState, type ReactNode } from 'react';
import { backend } from '../bridge/backend';
import type { GearInfo, NodeInfo, ParamInfo, ZoneInfo } from '../bridge/types';
import { ContextMenu, type MenuItem } from '../components/ContextMenu';
import { Fader, FADER_CAP } from '../components/Fader';
import { Knob } from '../components/Knob';
import { Led } from '../components/Controls';
import { MidiNode } from '../components/MidiLearn';
import { formatValue, toNormalised } from '../components/paramMath';
import { currentDrag, markDropped, useDrag, zoneAccepts } from '../state/dnd';
import { useMeters } from '../state/meters';
import { useRig } from '../state/rig';

const KEYS = ['a', 'b', 'c'] as const;
const LETTERS = 'ABC';
const FADER_HEIGHT = 188;

type Tone = 'main' | 'branch' | 'di' | 'master' | 'mic' | 'room';

export function MixerView() {
  const rig = useRig();
  const [tab, setTab] = useState(0);
  const mixer = rig.mixer;
  const snapshot = rig.rig;
  if (!mixer || !snapshot) return null;
  const type = snapshot.chainType;
  const branches = type === 'single' ? 1 : type === 'split3' ? 3 : 2;
  const zone = (id: string) => snapshot.zones.find((z) => z.id === id);
  const di = snapshot.zones.find((z) => z.stage === 'di');
  const master = zone('master');
  const param = (id: string) => mixer.params.find((p) => p.id === id);
  const set = (id: string) => (v: number) => rig.setParam(mixer.id, id, v);
  const nodeIn = (z: string) => {
    const id = zone(z)?.nodes[0];
    return id !== undefined ? rig.node(id) : undefined;
  };
  const busName = (b: number) => (type === 'single' ? 'Amp' : type === 'parallel' ? (b === 0 ? 'Amp L' : 'Amp R') : `Amp ${LETTERS[b]}`);
  // One cab shows at a time: a branch's, or in the single chain either of
  // its two cabs.
  const pair = type === 'single' ? (zone('b0.cab')?.nodes ?? []) : [];
  const tabs = type === 'single' ? Math.max(1, pair.length) : branches;
  const current = Math.min(tab, tabs - 1);
  const cab = type === 'single' ? (pair[current] !== undefined ? rig.node(pair[current]) : undefined) : nodeIn(`b${current}.cab`);
  const output = snapshot.globals.find((g) => g.id === 'global.outputLevel');

  return (
    <MidiNode id={mixer.id}>
      <div className="mixer" role="group" aria-label="Mixer">
        <div className="mixer__cheek mixer__cheek--left" />
        <div className="mixer__deck">
          <div className="mixer__head">
            <div className="mixer__brand">
              <span className="mixer__logo">OpenRig</span> Studio Mixer
            </div>
            {tabs > 1 && (
              <div className="mixer__tabs" role="tablist" aria-label="Cab">
                {Array.from({ length: tabs }, (_, b) => (
                  <button
                    key={b}
                    type="button"
                    role="tab"
                    aria-selected={current === b}
                    className={`mixer__tab mixer__tab--${b === 0 || type === 'parallel' ? 'main' : 'branch'}${current === b ? ' is-on' : ''}`}
                    onClick={() => setTab(b)}
                  >
                    Cab {type === 'single' ? b + 1 : type === 'parallel' ? (b === 0 ? 'L' : 'R') : LETTERS[b]}
                  </button>
                ))}
              </div>
            )}
          </div>
          <div className="mixer__strips">
            <section className="mixer__group mixer__group--cab" aria-label="Cab room">
              <GroupLabel>{cab ? cab.name : 'No cab'}</GroupLabel>
              <div className="mixer__row">
                {cab && cab.params.some((p) => p.id === 'mic1.level') ? (
                  <>
                    <MicStrip cab={cab} mic={1} />
                    <MicStrip cab={cab} mic={2} />
                    <RoomStrip cab={cab} />
                  </>
                ) : (
                  <div className="mixer__empty">
                    {cab ? 'This cab is an impulse response: its mics are part of the file.' : 'Add a cab to this branch to mix its mics and room.'}
                  </div>
                )}
              </div>
            </section>
            <section className="mixer__group" aria-label="Buses">
              <GroupLabel>Buses</GroupLabel>
              <div className="mixer__row">
                {Array.from({ length: branches }, (_, b) => {
                  const k = KEYS[b];
                  return (
                    <Strip
                      key={b}
                      tone={b === 0 || type === 'parallel' ? 'main' : 'branch'}
                      title={busName(b)}
                      subtitle={nodeIn(`b${b}.amp`)?.name ?? 'No amp'}
                      inserts={zone(`b${b}.post`)}
                      pan={param(`${k}.pan`)}
                      solo={param(`${k}.solo`)}
                      mute={param(`${k}.mute`)}
                      invert={param(`${k}.invert`)}
                      level={param(`${k}.level`)}
                      set={set}
                      meter={b}
                    />
                  );
                })}
                {di && (
                  <Strip
                    tone="di"
                    title="DI"
                    subtitle={param('di.tap')?.value ? 'Post FX' : 'Pre FX'}
                    inserts={di}
                    pan={param('di.pan')}
                    solo={param('di.solo')}
                    mute={param('di.mute')}
                    invert={param('di.invert')}
                    level={param('di.level')}
                    set={set}
                    meter={3}
                  >
                    <DiControls tap={param('di.tap')} delay={param('di.delay')} set={set} />
                  </Strip>
                )}
              </div>
            </section>
            {output && (
              <section className="mixer__group mixer__group--master" aria-label="Master">
                <GroupLabel>Master</GroupLabel>
                <div className="mixer__row">
                  <Strip
                    tone="master"
                    title="Master"
                    subtitle="Output"
                    inserts={master}
                    level={{ ...output, kind: 'continuous', skew: -12 }}
                    onLevel={(v) => rig.setGlobal(output.id, v)}
                    onGesture={(b) => rig.gesture(output.id, b)}
                    set={set}
                    meter="out"
                  />
                </div>
              </section>
            )}
          </div>
        </div>
        <div className="mixer__cheek mixer__cheek--right" />
      </div>
    </MidiNode>
  );
}

function GroupLabel({ children }: { children: ReactNode }) {
  return (
    <div className="mixer__group-label">
      <span>{children}</span>
    </div>
  );
}

// A mic of the cab room: its level, pan, solo, mute and polarity.
function MicStrip({ cab, mic }: { cab: NodeInfo; mic: 1 | 2 }) {
  const rig = useRig();
  const p = (id: string) => cab.params.find((x) => x.id === `mic${mic}.${id}`);
  const model = p('model');
  const distance = p('distance');
  const offset = p('x');
  const setCab = (id: string) => (v: number) => rig.setParam(cab.id, id, v);
  return (
    <MidiNode id={cab.id}>
      <Strip
        tone="mic"
        title={`Mic ${mic}`}
        subtitle={model?.choices?.[Math.round(model.value)] ?? ''}
        onTitle={() => rig.select({ kind: 'node', id: cab.id })}
        pan={p('pan')}
        solo={p('solo')}
        mute={p('mute')}
        invert={p('invert')}
        level={p('level')}
        set={setCab}
        meter={{ cab: cab.id, channel: mic === 1 ? 0 : 1 }}
      >
        <div className="strip__placement">
          {distance && <Knob param={distance} onChange={setCab(distance.id)} look="chrome" size={30} label="Distance" />}
          {offset && <Knob param={offset} onChange={setCab(offset.id)} look="chrome" size={30} label="Offset" />}
        </div>
      </Strip>
    </MidiNode>
  );
}

function RoomStrip({ cab }: { cab: NodeInfo }) {
  const rig = useRig();
  const p = (id: string) => cab.params.find((x) => x.id === `room.${id}`);
  const rooms = (cab.status.rooms as { name: string }[] | undefined) ?? [];
  const room = rooms[Math.round(p('type')?.value ?? 0)]?.name ?? 'Room';
  const predelay = p('predelay');
  return (
    <MidiNode id={cab.id}>
      <Strip
        tone="room"
        title="Room"
        subtitle={room}
        onTitle={() => rig.select({ kind: 'node', id: cab.id })}
        pan={p('width')}
        panLabel="Width"
        solo={p('solo')}
        mute={p('mute')}
        level={p('level')}
        set={(id) => (v) => rig.setParam(cab.id, id, v)}
        meter={{ cab: cab.id, channel: 2 }}
      >
        <div className="strip__placement">
          {predelay && <Knob param={predelay} onChange={(v) => rig.setParam(cab.id, predelay.id, v)} look="chrome" size={30} label="Pre-delay" />}
        </div>
      </Strip>
    </MidiNode>
  );
}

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

function Strip({ tone, title, subtitle, onTitle, inserts, pan, panLabel, solo, mute, invert, level, onLevel, onGesture, set, meter, children }: StripProps) {
  if (!level) return null;
  const muted = (mute?.value ?? 0) >= 0.5;
  const soloed = (solo?.value ?? 0) >= 0.5;
  return (
    <div className={`strip strip--${tone}${muted ? ' is-muted' : ''}${soloed ? ' is-soloed' : ''}`}>
      <button type="button" className="strip__label" onClick={onTitle} disabled={!onTitle} title={onTitle ? `Open ${title} in the cab room` : undefined}>
        <span className="strip__title">{title}</span>
        <span className="strip__subtitle" title={subtitle}>
          {subtitle}
        </span>
      </button>
      <div className="strip__top">
        {inserts && <InsertSlots zone={inserts} />}
        {children}
      </div>
      {/* Everything from the pan down lines up across the console. */}
      <div className="strip__bottom">
        {pan ? <Knob param={pan} onChange={set(pan.id)} look="chrome" size={38} label={panLabel ?? 'Pan'} /> : <div className="strip__knob-space" />}
        <div className="strip__buttons">
          <StripButton kind="solo" label="S" title={`Solo ${title}`} param={solo} set={set} />
          <StripButton kind="mute" label="M" title={`Mute ${title}`} param={mute} set={set} />
          <StripButton kind="invert" label="Ø" title={`Invert ${title}'s polarity`} param={invert} set={set} />
        </div>
        <div className="strip__fader">
          <Fader label={`${title} level`} param={level} onChange={onLevel ?? set(level.id)} onGesture={onGesture} height={FADER_HEIGHT} />
          <StripMeter which={meter} scale={level} />
        </div>
        <div className="strip__readout">{level.value <= level.min ? '−∞ dB' : formatValue(level, level.value)}</div>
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
  if (!param) return <span className="strip-btn strip-btn--blank" aria-hidden="true" />;
  const on = param.value >= 0.5;
  return (
    <button
      type="button"
      className={`strip-btn strip-btn--${kind}${on ? ' is-on' : ''}`}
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
  const meters = useMeters();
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
      className={`strip-meter${which === undefined ? ' is-dark' : ''}`}
      style={{ height: FADER_HEIGHT, paddingTop: FADER_CAP / 2, paddingBottom: FADER_CAP / 2 }}
      aria-hidden="true"
    >
      {levels.map((v, i) => (
        <div key={i} className="strip-meter__bar" style={{ height: travel }}>
          <div className="strip-meter__fill" style={{ clipPath: `inset(${(1 - fill(v)) * 100}% 0 0 0)` }} />
          {v >= 1 && <div className="strip-meter__clip" />}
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
  const canTake = !!drag && zoneAccepts(zone.role, drag.category);

  const drop = (unit?: NodeInfo) => {
    const item = currentDrag();
    setOver(null);
    if (!item || !zoneAccepts(zone.role, item.category)) return;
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
    <div className="inserts" role="list" aria-label={`${zone.label} inserts`}>
      {slots.map((unit, i) => (
        <div
          key={unit ? unit.id : `empty-${i}`}
          role="listitem"
          className={`insert${unit ? '' : ' insert--empty'}${unit?.bypass ? ' is-bypassed' : ''}${canTake && over === i ? ' is-over' : ''}${canTake && (unit || !full) ? ' is-armed' : ''}`}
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
                className="insert__power"
                aria-label={`${unit.name} on/off`}
                title={unit.bypass ? `${unit.name} is bypassed. Click to switch it on` : `${unit.name} is on. Click to bypass it`}
                aria-pressed={!unit.bypass}
                onClick={() => rig.setBypass(unit.id, !unit.bypass)}
              >
                <Led on={!unit.bypass} color="blue" size={6} />
              </button>
              <button
                type="button"
                className="insert__name"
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
              className="insert__add"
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

// Measures the amp path against the DI and sets the delay that lines them up.
function AutoAlign() {
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState('');
  return (
    <button
      type="button"
      className={`strip__align${error ? ' is-failed' : ''}`}
      disabled={busy}
      title={error || 'Auto-align: measure the amp path and delay the DI to match it'}
      onClick={() => {
        setBusy(true);
        setError('');
        // Let the button redraw before the measurement holds the engine's thread.
        setTimeout(() => void backend.invoke('diAutoAlign').then((r) => (setBusy(false), setError(r.ok ? '' : (r.error ?? 'Couldn’t measure')))), 30);
      }}
    >
      {busy ? '…' : 'Auto'}
    </button>
  );
}

function DiControls({ tap, delay, set }: { tap?: ParamInfo; delay?: ParamInfo; set: (id: string) => (v: number) => void }) {
  if (!tap || !delay) return null;
  const after = tap.value >= 0.5;
  return (
    <div className="strip__di">
      <div className="strip__tap" role="radiogroup" aria-label="DI tap">
        {['Pre', 'Post'].map((label, i) => (
          <button
            key={label}
            type="button"
            role="radio"
            aria-checked={after === (i === 1)}
            className={`strip__tap-btn${after === (i === 1) ? ' is-on' : ''}`}
            title={i === 0 ? 'Tap the DI before the effects' : 'Tap the DI after the stomps'}
            onClick={() => set(tap.id)(i)}
          >
            {label}
          </button>
        ))}
      </div>
      <Knob param={delay} onChange={set(delay.id)} look="chrome" size={30} label="Delay" />
      <AutoAlign />
    </div>
  );
}
