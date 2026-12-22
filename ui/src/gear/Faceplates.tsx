// Large gear views shown in the Gear View (the reference app's split-screen top
// half), drawn as physical objects: tolex, piping, machined panels, screws,
// grille cloth. Every faceplate is built from the block's parameter list,
// so new gear appears without UI changes; looks.ts sets colours and
// materials.
import { useRef, useState, type CSSProperties, type MouseEvent, type PointerEvent, type ReactNode } from 'react';
import type { NodeInfo, ParamInfo } from '../bridge/types';
import { ChoiceSelector, Footswitch, Led, ParamControl, ToggleSwitch } from '../components/Controls';
import { Fader } from '../components/Fader';
import { Knob } from '../components/Knob';
import { useMidiLearn, useParamTarget } from '../components/MidiLearn';
import { formatValue, fromNormalised, toNormalised } from '../components/paramMath';
import { useRig } from '../state/rig';
import { CloseIcon, FolderIcon } from '../views/icons';
import { CabRoom } from './CabRoom';
import { conesFor, lookFor, type Look } from './looks';
import { PedalMotif } from './PedalArt';

export function styleFor(look: Look): CSSProperties {
  return {
    '--body': look.body,
    '--ink': look.ink,
    '--accent': look.accent,
    '--piping': look.piping ?? '#cfcfcf',
    '--grille': look.grille ?? '#3a3a3a',
  } as CSSProperties;
}

function useNodeActions(node: NodeInfo) {
  const rig = useRig();
  return {
    set: (p: ParamInfo) => (v: number) => rig.setParam(node.id, p.id, v),
    toggleBypass: () => rig.setBypass(node.id, !node.bypass),
  };
}

function statusText(node: NodeInfo): string {
  const s = node.status;
  if (s.status === 'loading') return 'Loading…';
  if (s.status === 'failed') return (s.error as string) || 'Could not load the file';
  return '';
}

const powerParam = (on: boolean, name = 'Power'): ParamInfo => ({
  id: 'power',
  name,
  min: 0,
  max: 1,
  default: 1,
  value: on ? 1 : 0,
  unit: '',
  kind: 'toggle',
  skew: 0,
});

// ------------------------------------------------------------ small hardware

function Screws() {
  return (
    <>
      <span className="screw screw--tl" />
      <span className="screw screw--tr" />
      <span className="screw screw--bl" />
      <span className="screw screw--br" />
    </>
  );
}

function Corners() {
  return (
    <>
      <span className="corner corner--tl" />
      <span className="corner corner--tr" />
      <span className="corner corner--bl" />
      <span className="corner corner--br" />
    </>
  );
}

function Jewel({ on }: { on: boolean }) {
  return (
    <span className={`jewel${on ? ' is-on' : ''}`} aria-hidden="true">
      <span className="jewel__facets" />
    </span>
  );
}

function InputJacks() {
  return (
    <div className="amp-panel__jacks" aria-hidden="true">
      <span className="jack" />
      <span className="jack" />
    </div>
  );
}

// ---------------------------------------------------------------- amp heads

// The carry handle: one drawing, so the strap and the two end caps it runs
// into can't come apart. The caps sit on the amp's top edge; the strap rises
// out of them and its ends are hidden under them.
function AmpHandle() {
  const cap = (x: number) => (
    <g>
      <path d={`M${x} 26 V17 a3 3 0 0 1 3 -3 h30 a3 3 0 0 1 3 3 V26 Z`} fill="url(#amp-handle-metal)" stroke="rgba(0,0,0,0.55)" strokeWidth="0.6" />
      <path d={`M${x + 1.2} 17.2 a2 2 0 0 1 2 -2 h29.6 a2 2 0 0 1 2 2`} fill="none" stroke="rgba(255,255,255,0.75)" strokeWidth="0.7" />
      <circle cx={x + 18} cy="20.4" r="3.1" fill="#4b4e53" />
      <circle cx={x + 18} cy="20.1" r="2.5" fill="url(#amp-handle-rivet)" />
    </g>
  );
  return (
    <svg className="amp-head__handle" viewBox="0 0 236 26" aria-hidden="true">
      <defs>
        <linearGradient id="amp-handle-strap" x1="0" y1="0" x2="0" y2="1">
          <stop offset="0" stopColor="#4a4a4d" />
          <stop offset="0.35" stopColor="#2a2a2c" />
          <stop offset="1" stopColor="#0e0e0f" />
        </linearGradient>
        <linearGradient id="amp-handle-metal" x1="0" y1="0" x2="0" y2="1">
          <stop offset="0" stopColor="#e2e4e7" />
          <stop offset="0.5" stopColor="#a9adb3" />
          <stop offset="1" stopColor="#6c7076" />
        </linearGradient>
        <radialGradient id="amp-handle-rivet" cx="0.4" cy="0.35" r="0.8">
          <stop offset="0" stopColor="#f4f5f6" />
          <stop offset="1" stopColor="#8b8f95" />
        </radialGradient>
        <filter id="amp-handle-grain" x="0" y="0" width="100%" height="100%">
          <feTurbulence type="fractalNoise" baseFrequency="0.9" numOctaves="2" seed="7" result="noise" />
          <feColorMatrix in="noise" type="matrix" values="0 0 0 0 1  0 0 0 0 1  0 0 0 0 1  0 0 0 0.07 0" result="specks" />
          <feComposite in="specks" in2="SourceAlpha" operator="in" result="grain" />
          <feMerge>
            <feMergeNode in="SourceGraphic" />
            <feMergeNode in="grain" />
          </feMerge>
        </filter>
      </defs>
      {/* The shadow the strap throws on the amp's top. */}
      <path d="M40 25 H196" stroke="rgba(0,0,0,0.45)" strokeWidth="2.4" strokeLinecap="round" />
      {/* The strap: flat along the top, bending down into each cap. */}
      <path
        d="M21 26 C24 12 34 3 54 3 H182 C202 3 212 12 215 26 H203 C201 18 194 14 180 14 H56 C42 14 35 18 33 26 Z"
        fill="url(#amp-handle-strap)"
        filter="url(#amp-handle-grain)"
      />
      <path d="M26 17 C31 8 40 4.6 54 4.6 H182 C196 4.6 205 8 210 17" fill="none" stroke="rgba(255,255,255,0.2)" strokeWidth="1" strokeLinecap="round" />
      {cap(9)}
      {cap(191)}
    </svg>
  );
}

// `unit` is given when the head stands among other units on a board (a
// capture in a stomp or rack slot): it can then be selected, and its name
// opens the unit's menu, as a pedal's does.
function AmpBox({ look, node, children, unit }: { look: Look; node: NodeInfo; children: ReactNode; unit?: Omit<UnitProps, 'node'> }) {
  return (
    <div
      className={`amp-head${node.bypass ? ' is-bypassed' : ''}${unit?.selected ? ' is-selected' : ''}`}
      style={styleFor(look)}
      onPointerDown={unit?.onSelect}
    >
      <AmpHandle />
      <div className="amp-head__box">
        <Corners />
        <div className="amp-head__front">
          <div className="amp-head__grille">
            {unit?.onMenu ? (
              <UnitName node={node} onMenu={unit.onMenu} className={`logo logo--${look.logo ?? 'block'}`} />
            ) : (
              <span className={`logo logo--${look.logo ?? 'block'}`}>{node.name}</span>
            )}
          </div>
          {children}
        </div>
      </div>
    </div>
  );
}

function PowerSection({ node }: { node: NodeInfo }) {
  const { toggleBypass } = useNodeActions(node);
  return (
    <div className="amp-panel__power">
      <Jewel on={!node.bypass} />
      <ToggleSwitch param={powerParam(!node.bypass, 'Standby')} onChange={toggleBypass} />
    </div>
  );
}

export function AmpHead({ node, cab }: { node: NodeInfo; cab?: NodeInfo }) {
  const look = lookFor(node.type, node.category);
  const { set } = useNodeActions(node);
  const knobs = node.params.filter((p) => p.kind === 'continuous');
  const others = node.params.filter((p) => p.kind !== 'continuous');
  return (
    <div className="amp-stack">
      <AmpBox look={look} node={node}>
        <div className={`amp-panel amp-panel--${look.panel ?? 'black'}`}>
          <Screws />
          <InputJacks />
          <div className="amp-panel__knobs">
            {knobs.map((p) => (
              <Knob key={p.id} param={p} onChange={set(p)} look={look.knob} size={46} scale />
            ))}
          </div>
          {others.length > 0 && (
            <div className="amp-panel__switches">
              {others.map((p) => (
                <ParamControl key={p.id} param={p} onChange={set(p)} />
              ))}
            </div>
          )}
          <PowerSection node={node} />
        </div>
      </AmpBox>
      {cab && <CabBox node={cab} compact />}
    </div>
  );
}

// A capture amp: the same head, with a glass display instead of a panel print.
export function CaptureAmp({ node, cab, unit }: { node: NodeInfo; cab?: NodeInfo; unit?: Omit<UnitProps, 'node'> }) {
  const rig = useRig();
  const look = lookFor(node.type, node.category);
  const { set } = useNodeActions(node);
  // `model` is null, not missing, once a capture is cleared: updates are merged into what was there.
  const model = node.status.model as { name?: string; architecture?: string; sampleRate?: number; modeledBy?: string; gearType?: string } | null | undefined;
  const failed = node.status.status === 'failed' ? statusText(node) : '';
  const meta = model
    ? [
        model.gearType,
        model.architecture,
        model.sampleRate ? `${(model.sampleRate / 1000).toFixed(1)} kHz` : '',
        model.modeledBy ? `by ${model.modeledBy}` : '',
      ]
        .filter(Boolean)
        .join(' · ')
    : 'Load a .nam capture of any amp or pedal';
  const main = ['inputGain', 'outputLevel', 'mix'];
  const knobs = node.params.filter((p) => main.includes(p.id));
  const toggles = node.params.filter((p) => p.id === 'normalise');
  return (
    <div className="amp-stack">
      <AmpBox look={look} node={node} unit={unit}>
        <div className="amp-panel amp-panel--black amp-panel--capture">
          <Screws />
          <InputJacks />
          <div className="capture-display" aria-live="polite">
            <div className="capture-display__label">CAPTURE</div>
            <div className="capture-display__name">{model?.name ?? (node.status.status === 'loading' ? 'Loading…' : 'No capture loaded')}</div>
            {/* One line whatever it says, and both buttons always there: loading a capture moves nothing. */}
            <div className={`capture-display__meta${failed ? ' is-error' : ''}`} title={failed || meta}>
              {failed || meta}
            </div>
            <div className="capture-display__buttons">
              <button
                type="button"
                className="btn btn--accent btn--small btn--icon"
                title="Choose a .nam capture file from disk"
                onClick={() => rig.browseFile(node.id)}
              >
                <FolderIcon />
                Load capture…
              </button>
              <button type="button" className="btn btn--small btn--icon" title="Unload the capture" disabled={!model} onClick={() => rig.clearFile(node.id)}>
                <CloseIcon />
                Clear
              </button>
            </div>
          </div>
          <div className="amp-panel__knobs">
            {knobs.map((p) => (
              <Knob key={p.id} param={p} onChange={set(p)} look={look.knob} size={46} />
            ))}
          </div>
          {toggles.length > 0 && (
            <div className="amp-panel__switches">
              {toggles.map((p) => (
                <ToggleSwitch key={p.id} param={p} onChange={set(p)} />
              ))}
            </div>
          )}
          <PowerSection node={node} />
        </div>
        <CaptureStrip node={node} look={look} />
      </AmpBox>
      {cab && <CabBox node={cab} compact />}
    </div>
  );
}

// The processing around a capture: gate, compressor, tone EQ and reverb,
// one section at a time. A tab's lamp is lit while its section does
// something.
const CAPTURE_SECTIONS = [
  { id: 'gate', label: 'Gate', switches: ['gate'], knobs: ['gateThreshold', 'gateRelease', 'gateDepth'] },
  { id: 'comp', label: 'Comp', switches: ['comp', 'compPost'], knobs: ['compThreshold', 'compGain', 'compAttack'] },
  { id: 'eq', label: 'Tone EQ', switches: ['eqPost'], knobs: ['bass', 'bassFreq', 'mid', 'midFreq', 'midQ', 'treble', 'trebleFreq', 'presence', 'depth'] },
  { id: 'reverb', label: 'Reverb', switches: ['reverbType'], knobs: ['reverbTime', 'reverbPreDelay', 'reverbColour', 'reverbMix'] },
] as const;
const CAPTURE_LABELS: Record<string, string> = {
  gate: 'On',
  comp: 'On',
  compPost: 'Post',
  eqPost: 'Post',
  reverbType: 'Type',
  bassFreq: 'Freq',
  midFreq: 'Freq',
  midQ: 'Q',
  trebleFreq: 'Freq',
  reverbMix: 'Mix',
};

function CaptureStrip({ node, look }: { node: NodeInfo; look: Look }) {
  const { set } = useNodeActions(node);
  const [open, setOpen] = useState<(typeof CAPTURE_SECTIONS)[number]['id']>('gate');
  const param = (id: string) => node.params.find((p) => p.id === id);
  const value = (id: string) => param(id)?.value ?? 0;
  if (!param('gate')) return null;
  const lit: Record<string, boolean> = {
    gate: value('gate') >= 0.5,
    comp: value('comp') >= 0.5,
    eq: ['bass', 'mid', 'treble', 'presence', 'depth'].some((id) => Math.abs(value(id)) > 0.05),
    reverb: Math.round(value('reverbType')) > 0,
  };
  const section = CAPTURE_SECTIONS.find((s) => s.id === open)!;
  return (
    <div className="amp-panel amp-panel--black capture-strip">
      <div className="capture-strip__tabs" role="tablist" aria-label="Capture processing">
        {CAPTURE_SECTIONS.map((s) => (
          <button
            key={s.id}
            type="button"
            role="tab"
            aria-selected={s.id === open}
            className={`capture-strip__tab${s.id === open ? ' is-on' : ''}`}
            onClick={() => setOpen(s.id)}
          >
            <Led on={lit[s.id]!} color="green" size={7} />
            {s.label}
          </button>
        ))}
      </div>
      <div className="capture-strip__body" role="tabpanel" aria-label={section.label}>
        <div className="capture-strip__switches">
          {section.switches.map((id) => {
            const p = param(id);
            if (!p) return null;
            return p.kind === 'choice' ? (
              <ChoiceSelector key={id} param={p} onChange={set(p)} label={CAPTURE_LABELS[id]} />
            ) : (
              <ToggleSwitch key={id} param={p} onChange={set(p)} label={CAPTURE_LABELS[id]} />
            );
          })}
        </div>
        <div className="capture-strip__knobs">
          {section.knobs.map((id) => {
            const p = param(id);
            return p ? <Knob key={id} param={p} onChange={set(p)} look={look.knob} size={34} label={CAPTURE_LABELS[id]} /> : null;
          })}
        </div>
      </div>
    </div>
  );
}

// ------------------------------------------------------------------ cabinet

export function CabBox({ node, compact, children }: { node: NodeInfo; compact?: boolean; children?: ReactNode }) {
  const look = lookFor(node.type, node.category);
  const cones = conesFor(node.status);
  const on = node.params.find((p) => p.id === 'on');
  const off = node.bypass || (on ? on.value < 0.5 : false);
  return (
    <div className={`cab-box cab-box--${cones}${compact ? ' cab-box--compact' : ''}${off ? ' is-bypassed' : ''}`} style={styleFor(look)}>
      <Corners />
      <div className="cab-box__front">
        <div className="cab-box__grille">
          {Array.from({ length: cones }, (_, i) => (
            <span key={i} className="cab-box__cone" />
          ))}
        </div>
        <span className={`cab-box__logo logo logo--${look.logo ?? 'block'}`}>OpenRig</span>
        {children}
      </div>
    </div>
  );
}

// A cab that plays an IR file (F7): the file display and the cab's tone.
// Built-in cabs get the cab room instead (CabRoom.tsx).
export function Cabinet({ node }: { node: NodeInfo }) {
  const rig = useRig();
  const { set } = useNodeActions(node);
  if (node.status.builtIn === true) return <CabRoom node={node} />;
  const on = node.params.find((p) => p.id === 'on');
  const tone = node.params.filter((p) => p.kind === 'continuous');
  const toggles = node.params.filter((p) => p.kind === 'toggle' && p.id !== 'on');
  const irName = (node.status.irName as string) || '';
  return (
    <div className="cab-scene">
      <div className="cab-scene__cab">
        <CabBox node={node} />
      </div>
      <div className="cab-panel">
        <Screws />
        <div className="cab-panel__head">
          <span className="cab-panel__title">Impulse response</span>
          {on && <ToggleSwitch param={on} onChange={set(on)} label="Cab" />}
        </div>
        <div className="cab-panel__section">
          <div className="lcd">
            <div className="lcd__title">{irName || (node.status.status === 'loading' ? 'Loading…' : 'No IR loaded')}</div>
            <div className={`lcd__meta${node.status.status === 'failed' ? ' is-error' : ''}`}>
              {node.status.status === 'failed'
                ? statusText(node)
                : irName
                  ? `${node.status.stereo ? 'Stereo' : 'Mono'} · ${(((node.status.irLength as number) / (node.status.irSampleRate as number)) * 1000).toFixed(0)} ms · ${((node.status.irSampleRate as number) / 1000).toFixed(1)} kHz`
                  : 'Load a .wav impulse response (mono or stereo, up to 500 ms)'}
            </div>
          </div>
          <div className="cab-panel__buttons">
            <button
              type="button"
              className="btn btn--accent btn--small btn--icon"
              title="Choose a .wav impulse response from disk"
              onClick={() => rig.browseFile(node.id)}
            >
              <FolderIcon />
              Load IR…
            </button>
            <button
              type="button"
              className="btn btn--small btn--icon"
              title="Unload the impulse response"
              disabled={!irName}
              onClick={() => rig.clearFile(node.id)}
            >
              <CloseIcon />
              Clear
            </button>
          </div>
        </div>
        <div className="cab-panel__rule" />
        <span className="cab-panel__title">Cabinet</span>
        <div className="cab-panel__grid">
          {tone.map((p) => (
            <Knob key={p.id} param={p} onChange={set(p)} look="rack" size={38} />
          ))}
          {toggles.map((p) => (
            <ToggleSwitch key={p.id} param={p} onChange={set(p)} />
          ))}
        </div>
      </div>
    </div>
  );
}

// -------------------------------------------------------------------- pedal

interface UnitProps {
  node: NodeInfo;
  selected?: boolean;
  onSelect?: () => void;
  // Opens the unit's menu (swap model, bypass, remove) from its name.
  onMenu?: (e: MouseEvent) => void;
}

export function UnitName({ node, onMenu, className }: { node: NodeInfo; onMenu?: (e: MouseEvent) => void; className: string }) {
  if (!onMenu) return <div className={className}>{node.name}</div>;
  return (
    <button type="button" className={`${className} unit-name`} aria-haspopup="menu" title="Change model, bypass or remove" onClick={onMenu}>
      {node.name}
      <span className="unit-name__caret" aria-hidden="true" />
    </button>
  );
}

// A slide switch: a thumb in a slot, one stop under each legend.
function SlideSwitch({ stops, at, onPick, label }: { stops: string[]; at: number; onPick: (i: number) => void; label: string }) {
  return (
    <div className="slide" role="radiogroup" aria-label={label} style={{ '--stops': stops.length, '--at': at } as CSSProperties}>
      <div className="slide__legends">
        {stops.map((name, i) => (
          <button
            key={name}
            type="button"
            role="radio"
            aria-checked={at === i}
            className={`slide__legend${at === i ? ' is-on' : ''}`}
            onClick={() => onPick(i)}
          >
            {name}
          </button>
        ))}
      </div>
      <button type="button" className="slide__slot" tabIndex={-1} aria-hidden="true" onClick={() => onPick((at + 1) % stops.length)}>
        <span className="slide__thumb" />
      </button>
    </div>
  );
}

// The rocker of a wah or volume pedal, seen from above: drag it toe-down for
// more, heel-down for less. It tips as it moves.
function Treadle({ param, onChange }: { param: ParamInfo; onChange: (v: number) => void }) {
  const drag = useRef<{ y: number; n: number } | null>(null);
  const [active, setActive] = useState(false);
  const learn = useMidiLearn(useParamTarget(param.id));
  const n = toNormalised(param, param.value);
  const setNorm = (next: number) => {
    const value = fromNormalised(param, Math.max(0, Math.min(1, next)));
    if (value !== param.value) onChange(value);
  };
  return (
    <div
      className={`treadle${active ? ' is-active' : ''}${learn.learning ? ' is-learning' : ''}`}
      role="slider"
      tabIndex={0}
      aria-label={param.name}
      aria-valuemin={param.min}
      aria-valuemax={param.max}
      aria-valuenow={param.value}
      aria-valuetext={formatValue(param, param.value)}
      title={`${param.name}: drag up for toe down, down for heel down`}
      style={{ '--tip': n } as CSSProperties}
      onPointerDown={(e: PointerEvent<HTMLDivElement>) => {
        e.currentTarget.setPointerCapture(e.pointerId);
        drag.current = { y: e.clientY, n };
        setActive(true);
      }}
      onPointerMove={(e) => drag.current && setNorm(drag.current.n + (drag.current.y - e.clientY) / (e.shiftKey ? 900 : 180))}
      onPointerUp={() => {
        drag.current = null;
        setActive(false);
      }}
      onPointerCancel={() => {
        drag.current = null;
        setActive(false);
      }}
      onDoubleClick={() => onChange(param.default)}
      onWheel={(e) => setNorm(n - e.deltaY / 1200)}
      onKeyDown={(e) => {
        const step = e.shiftKey ? 0.01 : 0.05;
        if (e.key === 'ArrowUp' || e.key === 'ArrowRight') setNorm(n + step);
        else if (e.key === 'ArrowDown' || e.key === 'ArrowLeft') setNorm(n - step);
        else return;
        e.preventDefault();
      }}
      onContextMenu={learn.onContextMenu}
    >
      <div className="treadle__pad">
        <span className="treadle__word treadle__word--left">Output</span>
        <span className="treadle__word treadle__word--right">Input</span>
      </div>
      <span className="treadle__value">{formatValue(param, param.value)}</span>
      {learn.menu}
    </div>
  );
}

// A wah or a volume pedal: a cast rocker pedal seen from above, its lead in
// on the right and out on the left. The toe plate has the lamp, the slide
// switch and the trimmers; the rubber treadle is the control.
function TreadlePedal({ node, selected, onSelect, onMenu }: UnitProps) {
  const rig = useRig();
  const { set } = useNodeActions(node);
  const p = (id: string) => node.params.find((x) => x.id === id);
  const wah = node.type === 'wah';
  const rocker = p(wah ? 'pedal' : 'position');
  const mode = p('mode');
  const taper = p('taper');
  const auto = !!mode && mode.value >= 0.5;
  const trims = (wah ? ['sensitivity', 'resonance', 'level'] : ['minLevel']).map(p).filter((x): x is ParamInfo => !!x);
  return (
    <div className={`pedal-rocker${selected ? ' is-selected' : ''}${node.bypass ? ' is-bypassed' : ''}`} onPointerDown={onSelect}>
      {(['in', 'out'] as const).map((side) => (
        <span key={side} className={`pedal-rocker__lead pedal-rocker__lead--${side}`} aria-hidden="true">
          <span className="pedal-rocker__cable" />
          <span className="pedal-rocker__spring" />
          <span className="pedal-rocker__barrel" />
          <span className="pedal-rocker__elbow" />
        </span>
      ))}
      <div className="pedal-rocker__body">
        <div className="pedal-rocker__toe">
          <div className="pedal-rocker__row">
            <Led on={!node.bypass} color="red" size={10} />
            {wah && mode ? (
              <SlideSwitch
                label="Wah"
                stops={['On', 'Auto', 'Off']}
                at={node.bypass ? 2 : auto ? 1 : 0}
                onPick={(i) => {
                  if (i === 2) return rig.setBypass(node.id, true);
                  if (node.bypass) rig.setBypass(node.id, false);
                  if ((i === 1) !== auto) set(mode)(i);
                }}
              />
            ) : (
              <SlideSwitch label="Volume pedal" stops={['On', 'Off']} at={node.bypass ? 1 : 0} onPick={(i) => rig.setBypass(node.id, i === 1)} />
            )}
          </div>
          <div className="pedal-rocker__trims">
            {trims.map((t) => (
              <span key={t.id} className={t.id === 'sensitivity' && !auto ? 'is-idle' : undefined}>
                <Knob param={t} onChange={set(t)} look="chrome" size={26} />
              </span>
            ))}
            {taper && <SlideSwitch label="Taper" stops={taper.choices ?? []} at={Math.round(taper.value)} onPick={(i) => set(taper)(i)} />}
          </div>
        </div>
        {rocker && <Treadle param={rocker} onChange={set(rocker)} />}
        <div className="pedal-rocker__heel">
          <UnitName node={node} onMenu={onMenu} className="pedal-rocker__name" />
          <div className="pedal-rocker__brand">OpenRig</div>
        </div>
      </div>
    </div>
  );
}

export function Pedal({ node, selected, onSelect, onMenu }: UnitProps) {
  if (node.type === 'wah' || node.type === 'volume') return <TreadlePedal node={node} selected={selected} onSelect={onSelect} onMenu={onMenu} />;
  const look = lookFor(node.type, node.category);
  const { set, toggleBypass } = useNodeActions(node);
  // Many-position choices are rotary switches, so they sit with the knobs.
  const isDial = (p: ParamInfo) => p.kind === 'continuous' || (p.kind === 'choice' && (p.choices?.length ?? 0) > 4);
  const knobs = node.params.filter(isDial);
  const others = node.params.filter((p) => !isDial(p));
  const wide = knobs.length > 4;
  return (
    <div
      className={`pedal finish-${look.finish ?? 'gloss'} logo-${look.logo ?? 'block'} trim-${look.trim ?? 'none'}${wide ? ' pedal--wide' : ''}${selected ? ' is-selected' : ''}${node.bypass ? ' is-bypassed' : ''}`}
      style={styleFor(look)}
      onPointerDown={onSelect}
    >
      {/* A patch lead in each of the top sockets: in on the right, out on the left. */}
      {(['in', 'out'] as const).map((side) => (
        <span key={side} className={`pedal__lead pedal__lead--${side}`} aria-hidden="true">
          <span className="pedal__cable" />
          <span className="pedal__boot" />
          <span className="pedal__plug" />
          <span className="pedal__nut" />
        </span>
      ))}
      <div className="pedal__face">
        <Screws />
        <span className="pedal__trim" aria-hidden="true" />
        <PedalMotif type={node.type} />
        <div className="pedal__knobs">
          {knobs.map((p) => (
            <Knob ticks key={p.id} param={p} onChange={set(p)} look={look.knob} size={knobs.length > 3 ? 36 : 44} />
          ))}
        </div>
        {others.length > 0 && (
          <div className="pedal__switches">
            {others.map((p) =>
              p.kind === 'choice' ? <ChoiceSelector key={p.id} param={p} onChange={set(p)} /> : <ToggleSwitch key={p.id} param={p} onChange={set(p)} />,
            )}
          </div>
        )}
        <div className="pedal__label">
          <UnitName node={node} onMenu={onMenu} className="pedal__name" />
          <div className="pedal__brand">OpenRig</div>
        </div>
        <div className="pedal__foot">
          <span className="pedal__lamp">
            <Led on={!node.bypass} color="red" size={10} />
          </span>
          <Footswitch on={!node.bypass} onToggle={toggleBypass} label={`${node.name} on/off`} />
        </div>
      </div>
    </div>
  );
}

// ---------------------------------------------------------------- rack unit

// One control of a rack unit in a fixed-width cell, so long names wrap
// instead of running into each other. Glass (digital) faces add a readout.
function RackControl({
  param,
  onChange,
  look,
  size,
  readout,
}: {
  param: ParamInfo;
  onChange: (v: number) => void;
  look: Look;
  size: number;
  readout: boolean;
}) {
  return (
    <div className="rack-control">
      <ParamControl param={param} onChange={onChange} look={look.knob} size={size} />
      {readout && param.kind !== 'toggle' && <span className="rack-control__lcd">{formatValue(param, param.value)}</span>}
    </div>
  );
}

function RackControls({ node, look }: { node: NodeInfo; look: Look }) {
  const { set } = useNodeActions(node);
  const readout = look.face === 'glass';
  if (look.sliders) {
    // A graphic EQ: a bank of sliders, the level knob at the end.
    const bands = node.params.filter((p) => p.id.startsWith('band'));
    const rest = node.params.filter((p) => !p.id.startsWith('band'));
    return (
      <div className="rack-unit__controls rack-unit__controls--sliders">
        <div className="rack-sliders">
          {bands.map((p) => (
            <div key={p.id} className="rack-slider">
              <Fader param={p} onChange={set(p)} label={`${p.name} Hz`} height={112} marks={[]} bare />
              <span className="rack-slider__label">{p.name}</span>
            </div>
          ))}
        </div>
        {rest.map((p) => (
          <RackControl key={p.id} param={p} onChange={set(p)} look={look} size={40} readout={readout} />
        ))}
      </div>
    );
  }
  const byId = new Map(node.params.map((p) => [p.id, p]));
  const placed = new Set((look.columns ?? []).flat());
  const loose = node.params.filter((p) => !placed.has(p.id));
  const stacked = !!look.columns;
  return (
    <div className={`rack-unit__controls${stacked ? ' rack-unit__controls--columns' : ''}`}>
      {(look.columns ?? []).map((col, i) => (
        <div key={i} className="rack-column">
          {col
            .map((id) => byId.get(id))
            .filter((p): p is ParamInfo => !!p)
            .map((p) => (
              <RackControl key={p.id} param={p} onChange={set(p)} look={look} size={32} readout={readout} />
            ))}
        </div>
      ))}
      {loose.map((p) => (
        <RackControl key={p.id} param={p} onChange={set(p)} look={look} size={stacked ? 32 : 40} readout={readout} />
      ))}
    </div>
  );
}

export function RackUnit({ node, selected, onSelect, onMenu }: UnitProps) {
  const look = lookFor(node.type, node.category);
  const { toggleBypass } = useNodeActions(node);
  return (
    <div
      className={`rack-unit rack-unit--${look.face ?? 'black'}${selected ? ' is-selected' : ''}${node.bypass ? ' is-bypassed' : ''}`}
      style={styleFor(look)}
      onPointerDown={onSelect}
    >
      <div className="rack-unit__ear">
        <span className="rack-unit__hole" />
        <span className="rack-unit__hole" />
      </div>
      <div className="rack-unit__panel">
        <div className="rack-unit__power">
          <button
            type="button"
            className={`rack-unit__button${node.bypass ? '' : ' is-on'}`}
            aria-pressed={!node.bypass}
            aria-label={`${node.name} on/off`}
            onClick={toggleBypass}
          />
          <span className="rack-unit__led" aria-hidden="true" />
        </div>
        <div className="rack-unit__name">
          <UnitName node={node} onMenu={onMenu} className="rack-unit__title" />
          <span>OpenRig · {node.group}</span>
        </div>
        <RackControls node={node} look={look} />
      </div>
      <div className="rack-unit__ear">
        <span className="rack-unit__hole" />
        <span className="rack-unit__hole" />
      </div>
    </div>
  );
}

// A large view of any block, chosen by its shape.
export function GearFace({ node, cab }: { node: NodeInfo; cab?: NodeInfo }) {
  if (node.type === 'nam') return <CaptureAmp node={node} cab={cab} />;
  const look = lookFor(node.type, node.category);
  switch (look.shape) {
    case 'amp':
      return <AmpHead node={node} cab={cab} />;
    case 'cab':
      return <Cabinet node={node} />;
    case 'rack':
      return <RackUnit node={node} />;
    case 'pedal':
      return <Pedal node={node} />;
  }
}
