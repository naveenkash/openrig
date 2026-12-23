// Live Mode's setup: the switches, the pedal and the gestures.
import { btnClass, fieldClass, formLabelClass, formRowClass, livePadSwitchClass } from '../ui/classes';
import { useEffect, useState } from 'react';
import type { LiveProfile, LiveState } from '../bridge/types';
import { Modal } from '../components/Modal';
import { live } from '../state/live';
import { useMeter } from '../state/meters';
import { midi, useMidi } from '../state/midi';
import { LearnIcon } from '../components/icons';
import { Dropdown } from '../components/Dropdown';

const DEFAULT_PROFILE: LiveProfile = {
  switches: [80, 81, 82, 83].map((number) => ({ kind: 'cc', number })),
  channel: 0,
  momentary: true,
  holds: true,
  holdMs: 600,
  expressionCc: 11,
  expressionMin: 0,
  expressionMax: 127,
  expressionTarget: 'auto',
};

// The "Live controller" profile: how the pedalboard talks.
export function LiveSetup({ state, onClose }: { state: LiveState; onClose: () => void }) {
  const profile = useMidi().state.live ?? DEFAULT_PROFILE;
  const set = (change: Partial<LiveProfile>) => void midi.set({ live: { ...profile, ...change } });
  const setSwitch = (i: number, change: Partial<LiveProfile['switches'][number]>) =>
    set({ switches: profile.switches.map((s, k) => (k === i ? { ...s, ...change } : s)) });
  const close = () => {
    if (state.learning >= 0) void live.learn(-1);
    if (state.calibrating) void live.calibrate(false, false);
    onClose();
  };
  const learnButton = (what: number) =>
    state.learning === what ? (
      <button
        type="button"
        className={`${btnClass} is-small is-learning`}
        title="Waiting for the controller. Click to cancel"
        onClick={() => void live.learn(-1)}
      >
        {what === 4 ? 'Move the pedal…' : 'Press the switch…'}
      </button>
    ) : (
      <button
        type="button"
        className={`${btnClass} is-small is-icon`}
        title={what === 4 ? 'Learn: then move the pedal on your controller' : 'Learn: then press the switch on your controller'}
        onClick={() => void live.learn(what)}
      >
        <LearnIcon />
        Learn
      </button>
    );
  const number = (value: number, onChange: (n: number) => void, label: string, min = 0, max = 127) => (
    <input
      className={`${fieldClass} w-64!`}
      type="number"
      aria-label={label}
      min={min}
      max={max}
      value={value}
      onChange={(e) => {
        const n = Number(e.target.value);
        if (Number.isFinite(n)) onChange(Math.min(max, Math.max(min, Math.round(n))));
      }}
    />
  );

  return (
    <Modal
      title="Live Controller"
      onClose={close}
      width={620}
      footer={
        <button type="button" className={`${btnClass} is-accent`} onClick={close}>
          Done
        </button>
      }
    >
      <div className="flex flex-col gap-14">
        <p className="m-0 text-[12px] leading-[1.5] text-muted">Any MIDI pedalboard works. Press Learn, then the switch or pedal on your controller.</p>
        <div className="grid grid-cols-[1fr_1fr] gap-y-8 gap-x-16">
          {profile.switches.map((s, i) => (
            <div key={i} className="liveSetupSwitch flex items-center gap-8">
              <span className={livePadSwitchClass}>{i + 1}</span>
              <Dropdown
                className={fieldClass}
                aria-label={`Switch ${i + 1} sends`}
                value={s.kind}
                onChange={(e) => setSwitch(i, { kind: e.target.value as 'cc' | 'program' })}
              >
                <option value="cc">CC</option>
                <option value="program">Program</option>
              </Dropdown>
              {number(s.number, (n) => setSwitch(i, { number: n }), `Switch ${i + 1} number`)}
              {learnButton(i)}
            </div>
          ))}
        </div>
        <div className="liveSetupOptions flex flex-col gap-9">
          <label className={formRowClass}>
            <span className={formLabelClass}>Channel</span>
            <Dropdown className={fieldClass} value={profile.channel} onChange={(e) => set({ channel: Number(e.target.value) })}>
              <option value={0}>Any</option>
              {Array.from({ length: 16 }, (_, k) => (
                <option key={k + 1} value={k + 1}>
                  {k + 1}
                </option>
              ))}
            </Dropdown>
          </label>
          <label className="flex items-center gap-8 text-[12.5px]">
            <input type="checkbox" checked={profile.momentary} onChange={(e) => set({ momentary: e.target.checked })} />
            Momentary switches (they send a release)
          </label>
          <label className="flex items-center gap-8 text-[12.5px]">
            <input type="checkbox" checked={profile.holds} disabled={!profile.momentary} onChange={(e) => set({ holds: e.target.checked })} />
            Hold gestures, after
            {number(profile.holdMs, (n) => set({ holdMs: n }), 'Hold time in milliseconds', 250, 2000)}
            ms
          </label>
          <p className="m-0 text-[12px] leading-[1.5] text-muted">
            With hold gestures on, a tap acts when the switch is released. Program-change switches and latching switches act at once, and the mode is chosen on
            screen.
          </p>
        </div>
        <h3 className="mx-0 mt-4 mb-0 font-display text-[14px] tracking-[0.14em] uppercase text-muted">Expression pedal</h3>
        <div className="liveSetupExp grid grid-cols-[auto_auto_1fr] items-center gap-10">
          <label className={formRowClass}>
            <span className={formLabelClass}>CC</span>
            {number(profile.expressionCc, (n) => set({ expressionCc: n }), 'Expression CC', -1)}
          </label>
          {learnButton(4)}
          <label className={formRowClass}>
            <span className={formLabelClass}>Drives</span>
            <Dropdown
              className={fieldClass}
              value={profile.expressionTarget}
              onChange={(e) => set({ expressionTarget: e.target.value as LiveProfile['expressionTarget'] })}
            >
              <option value="auto">The first wah or volume pedal</option>
              <option value="wah">The first wah</option>
              <option value="volume">The first volume pedal</option>
              <option value="off">Nothing (use your own MIDI bindings)</option>
            </Dropdown>
          </label>
        </div>
        <PedalRange profile={profile} calibrating={state.calibrating} />
      </div>
    </Modal>
  );
}

// How far the pedal travels, and calibrating it by rocking it.
function PedalRange({ profile, calibrating }: { profile: LiveProfile; calibrating: boolean }) {
  const raw = useMeter((m) => m.live?.expression) ?? -1;
  const [seen, setSeen] = useState<[number, number] | null>(null);
  useEffect(() => {
    if (calibrating && raw >= 0) setSeen((s) => (s ? [Math.min(s[0], raw), Math.max(s[1], raw)] : [raw, raw]));
  }, [raw, calibrating]);
  return (
    <div className="flex items-center gap-10">
      <div className="relative flex-1 h-12 rounded-[6px] bg-[#050506] [box-shadow:inset_0_1px_3px_#000]" aria-hidden="true">
        <span
          className="absolute top-3 bottom-3 rounded-[3px] bg-[rgba(77,255,142,0.35)]"
          style={{ left: `${(profile.expressionMin / 127) * 100}%`, right: `${100 - (profile.expressionMax / 127) * 100}%` }}
        />
        {calibrating && seen && (
          <span
            className="absolute top-3 bottom-3 rounded-[3px] bg-[rgba(255,196,77,0.6)]"
            style={{ left: `${(seen[0] / 127) * 100}%`, right: `${100 - (seen[1] / 127) * 100}%` }}
          />
        )}
        {raw >= 0 && <span className="absolute -top-2 -bottom-2 w-2 -ml-1 bg-[#f6f3ea]" style={{ left: `${(raw / 127) * 100}%` }} />}
      </div>
      <span className="text-[11.5px] font-semibold text-muted tabular-nums whitespace-nowrap">
        {profile.expressionMin}–{profile.expressionMax}
        {raw >= 0 ? ` · now ${raw}` : ''}
      </span>
      {calibrating ? (
        <>
          <button type="button" className={`${btnClass} is-small is-accent`} onClick={() => void live.calibrate(false, true).then(() => setSeen(null))}>
            Keep
          </button>
          <button type="button" className={`${btnClass} is-small`} onClick={() => void live.calibrate(false, false).then(() => setSeen(null))}>
            Cancel
          </button>
        </>
      ) : (
        <button type="button" className={`${btnClass} is-small`} onClick={() => void live.calibrate(true)} title="Rock the pedal heel to toe, then Keep">
          Calibrate
        </button>
      )}
    </div>
  );
}
