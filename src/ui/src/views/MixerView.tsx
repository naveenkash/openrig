// The mixer (F3, F3b, F18), laid out like the reference app's: the cab room's
// channels for the cab on the selected tab (Mic 1, Mic 2, Room), then a bus
// strip per amp branch with its rack inserts, the DI with its inserts, and
// the master with its inserts and output meter. Every strip has solo, mute
// and polarity; insert slots take gear dropped from the browser.
import { mixerCheekClass, mixerGroupClass } from '../ui/classes';
import { useState, type ReactNode } from 'react';
import { backend } from '../bridge/backend';
import type { NodeInfo, ParamInfo } from '../bridge/types';
import { Knob } from '../components/Knob';
import { MidiNode } from '../components/MidiLearn';
import { useRig } from '../state/rig';
import { Strip } from './MixerStrip';

const KEYS = ['a', 'b', 'c'] as const;

const LETTERS = 'ABC';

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
      <div className="mixer flex items-stretch [filter:drop-shadow(0_26px_30px_rgba(0,0,0,0.75))]" role="group" aria-label="Mixer">
        <div className={`${mixerCheekClass} is-left`} />
        <div className="px-6 pt-12 pb-16 bg-[#23252a] [background-image:linear-gradient(rgba(255,255,255,0.07),rgba(0,0,0,0.28)),var(--tex-brushed)] [background-size:auto,512px_128px] [background-blend-mode:normal,soft-light] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.16),inset_0_-1px_0_rgba(0,0,0,0.6)]">
          <div className="mixerHead flex items-center justify-between gap-24 px-12 pt-0 pb-10">
            <div className="font-display text-[12px] font-bold tracking-[0.24em] uppercase text-[#9aa0aa] px-12 pt-0 pb-10 [text-shadow:0_1px_0_rgba(0,0,0,0.8)] in-[.mixerHead]:p-0">
              <span className="font-script text-[19px] tracking-[0] normal-case text-[#e8e2d4] mr-6">OpenRig</span> Studio Mixer
            </div>
            {tabs > 1 && (
              <div
                className="flex rounded-[5px] overflow-hidden [box-shadow:0_0_0_1px_#000,0_2px_4px_rgba(0,0,0,0.6),inset_0_1px_0_rgba(255,255,255,0.06)]"
                role="tablist"
                aria-label="Cab"
              >
                {Array.from({ length: tabs }, (_, b) => (
                  <button
                    key={b}
                    type="button"
                    role="tab"
                    aria-selected={current === b}
                    className={`mixerTab [--tone:var(--path)] relative border-0 px-16 pt-6 pb-7 cursor-pointer font-display text-[12px] font-extrabold tracking-[0.16em] uppercase text-[#8a909b] [background:linear-gradient(#2c2f35,#1b1d21)] [&.is-branch]:[--tone:var(--branch)] [.mixerTab+&]:[border-left:1px_solid_#000] after:content-[''] after:absolute after:left-10 after:right-10 after:bottom-2 after:h-2 after:rounded-[2px] after:[background:var(--tone)] after:opacity-25 [&.is-on]:text-[#f4efe2] [&.is-on]:[background:linear-gradient(#3a3e45,#25282d)] [&.is-on]:[text-shadow:0_0_8px_rgba(255,255,255,0.25)] [&.is-on]:after:opacity-100 [&.is-on]:after:[box-shadow:0_0_8px_var(--tone)] is-${b === 0 || type === 'parallel' ? 'main' : 'branch'} ${current === b ? 'is-on' : ''}`}
                    onClick={() => setTab(b)}
                  >
                    Cab {type === 'single' ? b + 1 : type === 'parallel' ? (b === 0 ? 'L' : 'R') : LETTERS[b]}
                  </button>
                ))}
              </div>
            )}
          </div>
          <div className="flex items-stretch gap-0">
            <section className={`${mixerGroupClass} is-cab`} aria-label="Cab room">
              <GroupLabel>{cab ? cab.name : 'No cab'}</GroupLabel>
              <div className="flex flex-1 items-stretch">
                {cab && cab.params.some((p) => p.id === 'mic1.level') ? (
                  <>
                    <MicStrip cab={cab} mic={1} />
                    <MicStrip cab={cab} mic={2} />
                    <RoomStrip cab={cab} />
                  </>
                ) : (
                  <div className="w-300 m-8 p-24 grid place-items-center text-center rounded-[6px] text-[12px] leading-[1.5] text-[#7c828c] bg-[rgba(0,0,0,0.22)] [box-shadow:var(--recess)]">
                    {cab ? 'This cab is an impulse response: its mics are part of the file.' : 'Add a cab to this branch to mix its mics and room.'}
                  </div>
                )}
              </div>
            </section>
            <section className={mixerGroupClass} aria-label="Buses">
              <GroupLabel>Buses</GroupLabel>
              <div className="flex flex-1 items-stretch">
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
              <section className={`${mixerGroupClass} is-master`} aria-label="Master">
                <GroupLabel>Master</GroupLabel>
                <div className="flex flex-1 items-stretch">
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
        <div className={`${mixerCheekClass} is-right`} />
      </div>
    </MidiNode>
  );
}

function GroupLabel({ children }: { children: ReactNode }) {
  return (
    <div className="flex items-center gap-8 px-10 pt-0 pb-6 before:content-[''] before:flex-1 before:h-1 before:[background:linear-gradient(90deg,transparent,rgba(255,255,255,0.14))] before:[box-shadow:0_1px_0_rgba(0,0,0,0.7)] after:content-[''] after:flex-1 after:h-1 after:[background:linear-gradient(90deg,transparent,rgba(255,255,255,0.14))] after:[box-shadow:0_1px_0_rgba(0,0,0,0.7)] [&&]:after:[background:linear-gradient(90deg,rgba(255,255,255,0.14),transparent)] [&_span]:truncate [&_span]:font-display [&_span]:text-[10px] [&_span]:font-bold [&_span]:tracking-[0.26em] [&_span]:uppercase [&_span]:text-[#8d939d] [&_span]:[text-shadow:0_1px_0_rgba(0,0,0,0.9)] [&_span]:max-w-260">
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
        <div className="flex flex-col items-center gap-6 pt-4">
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
        <div className="flex flex-col items-center gap-6 pt-4">
          {predelay && <Knob param={predelay} onChange={(v) => rig.setParam(cab.id, predelay.id, v)} look="chrome" size={30} label="Pre-delay" />}
        </div>
      </Strip>
    </MidiNode>
  );
}

// Measures the amp path against the DI and sets the delay that lines them up.
function AutoAlign() {
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState('');
  return (
    <button
      type="button"
      className={`h-18 py-0 px-7 [border:1px_solid_#000] rounded-[4px] cursor-pointer text-muted font-display text-[10px] font-bold tracking-[0.12em] uppercase [background:linear-gradient(#34373e,#24262b)] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.08)] hover:not-disabled:text-ink [&.is-failed]:text-[#ff9a9a] ${error ? 'is-failed' : ''}`}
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
    <div className="flex flex-col items-center gap-8">
      <div className="flex rounded-[4px] overflow-hidden [box-shadow:0_0_0_1px_#000,0_2px_3px_rgba(0,0,0,0.6)]" role="radiogroup" aria-label="DI tap">
        {['Pre', 'Post'].map((label, i) => (
          <button
            key={label}
            type="button"
            role="radio"
            aria-checked={after === (i === 1)}
            className={`stripTapBtn border-0 py-4 px-8 cursor-pointer font-display text-[11px] font-extrabold tracking-[0.1em] uppercase text-[#8f96a3] [background:linear-gradient(#2e3137,#1d1f24)] [.stripTapBtn+&]:[border-left:1px_solid_#000] [&.is-on]:text-[#d8ecff] [&.is-on]:[background:linear-gradient(#26508a,#183559)] [&.is-on]:[text-shadow:0_0_6px_rgba(74,163,255,0.7)] ${after === (i === 1) ? 'is-on' : ''}`}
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
