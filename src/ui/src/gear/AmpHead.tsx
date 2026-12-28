// Amp heads: a rendered picture (tools/gearart) with live controls on it. The
// panel is built from the block's parameter list, so a new amp appears without
// UI changes; looks.ts sets its colours and materials,
// for the picture as well.
import { btnClass } from '../ui/classes';
import { useState, type CSSProperties, type ReactNode } from 'react';
import type { NodeInfo, ParamInfo } from '../bridge/types';
import { ChoiceSelector, Led, ParamControl, Rocker, ToggleSwitch } from '../components/Controls';
import { Knob } from '../components/Knob';
import { GearArt } from '../components/GearArt';
import { CloseIcon, FolderIcon } from '../components/icons';
import { useRig } from '../state/rig';
import { powerParam, statusText, styleFor, UnitName, type UnitProps, useNodeActions } from './faceParts';
import { lookFor, type Look } from './looks';
import { ampPicture, socketOf } from './pictures';

function Jewel({ on }: { on: boolean }) {
  return <span className={`jewel${on ? ' is-on' : ''}`} aria-hidden="true" />;
}

// One channel of a panel printed in channels: its two numbered sockets over its name, then its controls.
// The lead is in the socket the picture shows it in; pressing another moves it there.
function Channel({
  name,
  first,
  input,
  onPlug,
  children,
}: {
  name: string;
  first: number;
  input?: ParamInfo;
  onPlug: (socket: number) => void;
  children: ReactNode;
}) {
  return (
    <div className="amp-panel__channel">
      <div className="amp-panel__channel-in">
        <div className="amp-panel__channel-jacks">
          {[0, 1].map((n) => (
            <div key={n} className="amp-panel__socket">
              <span aria-hidden="true">{n + 1}</span>
              <button
                type="button"
                className="jack"
                disabled={!input}
                aria-label={`${name} input ${n + 1}`}
                aria-pressed={input?.value === first + n}
                onClick={() => onPlug(first + n)}
              />
            </div>
          ))}
        </div>
        <div className="amp-panel__channel-name">{name}</div>
      </div>
      {children}
    </div>
  );
}

// The sockets are in the picture: this keeps their place and prints the word.
function InputJacks() {
  return (
    <div className="amp-panel__jacks" aria-hidden="true">
      <span className="jack" />
      <span className="jack" />
    </div>
  );
}

// `unit` is given when the head stands among other units on a board (a
// capture in a stomp or rack slot): it can then be selected, and its name
// opens the unit's menu, as a pedal's does.
function AmpBox({ look, node, children, unit }: { look: Look; node: NodeInfo; children: ReactNode; unit?: Omit<UnitProps, 'node'> }) {
  return (
    <div
      className={`amp-head${look.combo ? ' amp-head--combo' : ''}${node.bypass ? ' is-bypassed' : ''}${unit?.selected ? ' is-selected' : ''}`}
      style={styleFor(look)}
      onPointerDown={unit?.onSelect}
    >
      <GearArt name={ampPicture(node)} shape="amp" />
      <div className="amp-head__box">
        <div className="amp-head__front">
          <div className="amp-head__grille">
            {/* An amp's name is a badge in its picture. A capture's is written here, as it can be a button. */}
            {node.type === 'nam' ? (
              <UnitName node={node} onMenu={unit?.onMenu} className={`logo logo--${look.logo ?? 'block'}`} />
            ) : (
              <span className="sr-only">{node.name}</span>
            )}
          </div>
          {children}
        </div>
      </div>
      {/* The lead again, over everything printed on the panel: it hangs in front of the words, never behind them. */}
      <GearArt name={`${ampPicture(node)}.lead`} shape="amp" over />
    </div>
  );
}

// A gold or black panel has rocker switches; the others have bats, and a lamp beside the power.
const hasRockers = (look: Look) => look.panel === 'gold' || (look.panel ?? 'black') === 'black';

function PanelRocker({ param, onChange, lamp }: { param: ParamInfo; onChange: (v: number) => void; lamp?: boolean }) {
  const on = param.value >= 0.5;
  return (
    <div className="toggle">
      <div className="knob__label">{param.name}</div>
      <Rocker on={on} onToggle={() => onChange(on ? 0 : 1)} label={param.name} lamp={!!lamp} />
    </div>
  );
}

// Selectors that are rotary switches on the amp, and stand in the row with the knobs.
const ROTARY = ['vibspeed', 'vibmode'];
// The dials under each printed heading, in panel order.
function sectionsOf(knobs: ParamInfo[], sections: [string, number][]) {
  let from = 0;
  return sections.map(([heading, count]) => ({ heading, dials: knobs.slice(from, (from += count)) }));
}
// "Vib-Trem Volume" under VOLUME is printed "Vib-Trem", and "Normal Treble" under NORMAL "Treble".
const sectionLabel = (name: string, heading: string) => name.replace(new RegExp(`^${heading}\\s+|\\s+${heading}$`, 'i'), '') || name;

// The knobs that shape tone, which a printed line joins, in whatever order the amp has them.
const TONE = ['bass', 'middle', 'treble'];
const dialClass = (id: string, tone: string[]) =>
  `amp-panel__dial${tone.includes(id) ? ' amp-panel__dial--tone' : ''}${id === tone[0] ? ' amp-panel__dial--first' : ''}${id === tone.at(-1) ? ' amp-panel__dial--last' : ''}`;

function PowerSection({ node, look }: { node: NodeInfo; look: Look }) {
  const { toggleBypass } = useNodeActions(node);
  if (look.lamp)
    return (
      <div className="amp-panel__power">
        <button
          type="button"
          role="switch"
          aria-checked={!node.bypass}
          aria-label="Power"
          className={`jewel jewel--switch${node.bypass ? '' : ' is-on'}`}
          onClick={toggleBypass}
        />
      </div>
    );
  if (hasRockers(look))
    return (
      <div className="amp-panel__power">
        <PanelRocker param={powerParam(!node.bypass, 'Power')} onChange={toggleBypass} lamp />
      </div>
    );
  return (
    <div className="amp-panel__power">
      <Jewel on={!node.bypass} />
      <ToggleSwitch param={powerParam(!node.bypass, 'Standby')} onChange={toggleBypass} />
    </div>
  );
}

export function AmpHead({ node }: { node: NodeInfo }) {
  const look = lookFor(node.type, node.category);
  const { set } = useNodeActions(node);
  // A panel in sections holds its switches in them too: everything, in panel order, up to the sections' count.
  const sectioned = look.sections?.reduce((n, [, count]) => n + count, 0) ?? 0;
  // Which socket the lead is in is set at the sockets, not by a control of its own.
  const input = socketOf(node);
  const controls = node.params.filter((p) => p !== input);
  const knobs = controls.filter((p, i) => i < sectioned || p.kind === 'continuous' || ROTARY.includes(p.id));
  const others = controls.filter((p) => !knobs.includes(p));
  const tone = knobs.map((p) => p.id).filter((id) => TONE.includes(id));
  // Eight dials share the row only if each is a little smaller.
  const crowded = knobs.length > 7;
  const packed = knobs.length > 10;
  const dial = (p: ParamInfo, heading?: string) =>
    p.kind === 'toggle' ? (
      <div key={p.id} className="amp-panel__dial amp-panel__dial--switch">
        <ToggleSwitch param={p} onChange={set(p)} label={sectionLabel(p.name, heading ?? '')} />
      </div>
    ) : (
      <div key={p.id} className={heading ? 'amp-panel__dial' : dialClass(p.id, tone)}>
        <Knob
          param={p}
          onChange={set(p)}
          look={look.knob}
          size={look.skirt ? (packed ? 26 : crowded ? 30 : 34) : packed ? 36 : crowded ? 40 : 46}
          skirt={look.skirt}
          // Under a heading the dial's own name drops that word, and it has a pointer and no numbers, as printed.
          label={heading ? sectionLabel(p.name, heading) : undefined}
          scale={!heading && !look.skirt && p.kind === 'continuous'}
          ticks={!heading && p.kind !== 'continuous'}
        />
      </div>
    );
  return (
    <div className="amp-stack">
      <AmpBox look={look} node={node}>
        <div className={`amp-panel amp-panel--${look.panel ?? 'black'}`}>
          {!look.channels && <InputJacks />}
          <div className={`amp-panel__knobs${crowded ? ' amp-panel__knobs--crowded' : ''}${packed ? ' amp-panel__knobs--packed' : ''}`}>
            {look.sections
              ? sectionsOf(knobs, look.sections).map(({ heading, dials }, channel) =>
                  look.channels ? (
                    <Channel key={heading} name={heading} first={channel * 2} input={input} onPlug={(socket) => input && set(input)(socket)}>
                      {dials.map((p) => dial(p, heading))}
                    </Channel>
                  ) : (
                    <div key={heading} className="amp-panel__section" style={{ '--gap': `${heading.length * 0.72 + 0.9}em` } as CSSProperties}>
                      <div className="amp-panel__section-dials">{dials.map((p) => dial(p, heading))}</div>
                      <div className="amp-panel__section-name">{heading}</div>
                    </div>
                  ),
                )
              : knobs.map((p) => dial(p))}
          </div>
          {others.length > 0 && (
            <div className="amp-panel__switches">
              {others.map((p) =>
                hasRockers(look) && p.kind === 'toggle' ? (
                  <PanelRocker key={p.id} param={p} onChange={set(p)} />
                ) : (
                  <ParamControl key={p.id} param={p} onChange={set(p)} />
                ),
              )}
            </div>
          )}
          <PowerSection node={node} look={look} />
        </div>
      </AmpBox>
    </div>
  );
}

// A capture amp: the same head, with a glass display instead of a panel print.
export function CaptureAmp({ node, unit }: { node: NodeInfo; unit?: Omit<UnitProps, 'node'> }) {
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
          <PowerSection node={node} look={look} />
        </div>
        <CaptureStrip node={node} look={look} />
      </AmpBox>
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
