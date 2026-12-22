// Amp heads, drawn as physical objects: tolex, piping, machined panels. The
// panel is built from the block's parameter list, so a new amp appears without
// UI changes; looks.ts sets its colours and materials.
import { btnClass } from '../ui/classes';
import { useState, type ReactNode } from 'react';
import type { NodeInfo } from '../bridge/types';
import { ChoiceSelector, Led, ParamControl, ToggleSwitch } from '../components/Controls';
import { Knob } from '../components/Knob';
import { CloseIcon, FolderIcon } from '../components/icons';
import { useRig } from '../state/rig';
import { CabBox } from './CabBox';
import { Corners, powerParam, Screws, statusText, styleFor, UnitName, type UnitProps, useNodeActions } from './faceParts';
import { lookFor, type Look } from './looks';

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
                className={`${btnClass} is-accent is-small is-icon`}
                title="Choose a .nam capture file from disk"
                onClick={() => rig.browseFile(node.id)}
              >
                <FolderIcon />
                Load capture…
              </button>
              <button
                type="button"
                className={`${btnClass} is-small is-icon`}
                title="Unload the capture"
                disabled={!model}
                onClick={() => rig.clearFile(node.id)}
              >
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
