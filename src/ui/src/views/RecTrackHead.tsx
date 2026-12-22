// The head of a track: name, arm, mute, solo and meter.
import { useState, type CSSProperties, type ReactNode } from 'react';
import type { RecProject, RecTrack, RecorderStatus } from '../bridge/types';
import { rec, report } from '../state/recorder';
import { Dropdown } from '../components/Dropdown';
import { LANE_H, TRACK_COLORS } from './recView';

export function TrackHead({ project, k, track, status }: { project: RecProject; k: number; track: RecTrack; status: RecorderStatus | undefined }) {
  const selected = project.selected === k;
  const [editing, setEditing] = useState<string | null>(null);
  const frozen = status?.frozen[k] ?? 1;
  const peak = status?.peaks[k] ?? 0;
  const set = (change: Record<string, unknown>) => void rec.track(k, change).then(report);
  const commit = () => {
    if (editing !== null && editing.trim()) set({ name: editing.trim() });
    setEditing(null);
  };
  return (
    <div
      data-track-head
      className={`group/recHead relative flex items-center gap-7 py-0 pr-6 pl-0 [border-bottom:1px_solid_#000] cursor-default [background:linear-gradient(#202227,#1a1b1f)] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.045)] before:content-[''] before:self-stretch before:w-4 before:flex-none before:[background:var(--clip)] before:opacity-55 [&.is-selected]:[background:linear-gradient(#2b2d33,#232529)] [&.is-selected]:before:opacity-100 [&.is-selected]:before:[box-shadow:0_0_8px_var(--clip)] ${selected ? 'is-selected' : ''} ${track.arm ? 'is-armed' : ''}`}
      style={{ '--clip': TRACK_COLORS[k % TRACK_COLORS.length], height: LANE_H } as CSSProperties}
      onPointerDown={(e) => {
        if (!selected && !(e.target as Element).closest('button, select, input')) void rec.select(k).then(report);
      }}
    >
      <span className="flex-none w-14 text-center font-display text-[13px] font-bold text-faint group-[.is-selected]/recHead:text-ink">{k + 1}</span>
      <div className="flex-1 min-w-0 flex flex-col gap-4">
        {editing !== null ? (
          <input
            className="w-full h-17 py-0 px-4 [font:inherit] [&&]:text-[11.5px] text-ink [background:var(--well)] [border:1px_solid_#5a4511] rounded-[3px] [outline:none]"
            aria-label="Track name"
            autoFocus
            value={editing}
            maxLength={40}
            onChange={(e) => setEditing(e.target.value)}
            onBlur={commit}
            onKeyDown={(e) => {
              if (e.key === 'Enter') commit();
              if (e.key === 'Escape') setEditing(null);
              e.stopPropagation();
            }}
          />
        ) : (
          <span
            className="truncate text-[11.5px] font-semibold text-[#d8d4ca]"
            title={`${track.name} — double-click to rename. Rig: ${track.rigBypass ? 'off' : track.rigName}`}
            onDoubleClick={() => setEditing(track.name)}
          >
            {track.name}
          </span>
        )}
        <div className="flex items-center gap-3">
          <HeadButton
            kind="arm"
            on={track.arm}
            title={track.arm ? 'Armed: records when you press Record' : 'Arm for recording'}
            onClick={() => set({ arm: !track.arm })}
          >
            <circle cx="6" cy="6" r="3.2" fill="currentColor" />
          </HeadButton>
          <HeadButton kind="mute" on={track.mute} title="Mute" onClick={() => set({ mute: !track.mute })}>
            <text x="6" y="9.2" textAnchor="middle">
              M
            </text>
          </HeadButton>
          <HeadButton kind="solo" on={track.solo} title="Solo" onClick={() => set({ solo: !track.solo })}>
            <text x="6" y="9.2" textAnchor="middle">
              S
            </text>
          </HeadButton>
          <HeadButton
            kind="rig"
            on={!track.rigBypass}
            title={track.rigBypass ? 'Rig off: plays as recorded' : `Rig on: ${track.rigName}`}
            onClick={() => set({ rigBypass: !track.rigBypass })}
          >
            <rect x="2" y="3" width="8" height="6.5" rx="1" fill="none" stroke="currentColor" strokeWidth="1.2" />
            <circle cx="4.5" cy="7.3" r="0.9" fill="currentColor" />
            <circle cx="7.5" cy="7.3" r="0.9" fill="currentColor" />
          </HeadButton>
          <Dropdown
            className="h-18 ml-2 py-0 px-2 text-[10px] font-semibold text-muted cursor-pointer [background:var(--well)] [border:1px_solid_#000] rounded-[4px] [box-shadow:var(--recess)]"
            aria-label={`${track.name} input`}
            value={track.input}
            onChange={(e) => set({ input: e.target.value })}
          >
            <option value="left">In 1</option>
            <option value="right">In 2</option>
            <option value="stereo">1+2</option>
          </Dropdown>
        </div>
      </div>
      {!track.rigBypass && frozen < 1 && (
        <span className="absolute right-16 top-4 text-[9px] font-bold text-[#ffc44d] tabular-nums" title="Rendering the track with its rig">
          {Math.round(frozen * 100)}%
        </span>
      )}
      <HeadMeter peak={peak} />
    </div>
  );
}

function HeadButton({ kind, on, title, onClick, children }: { kind: string; on: boolean; title: string; onClick: () => void; children: ReactNode }) {
  return (
    <button
      type="button"
      data-kind={kind}
      className={`w-20 h-18 grid place-items-center p-0 cursor-pointer [border:1px_solid_#000] rounded-[4px] text-[#7c808a] [background:linear-gradient(#34373e,#25272c)] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.08)] text-[10px] font-extrabold [&_text]:[fill:currentColor] [&_text]:text-[9px] [&_text]:font-extrabold [&_text]:[font-family:Inter,sans-serif] [&&]:hover:text-[#c9ccd2] [&.is-arm]:text-[#8a3b35] [&.is-arm.is-on]:text-[#ff5a48] [&.is-arm.is-on]:[background:linear-gradient(#4e2421,#351816)] [&.is-arm.is-on]:[box-shadow:inset_0_1px_0_rgba(255,255,255,0.08),0_0_6px_rgba(255,75,59,0.45)] [&.is-mute.is-on]:text-[#1d1606] [&.is-mute.is-on]:[background:linear-gradient(#ffd36e,#e0a62a)] [&.is-solo.is-on]:text-[#06180d] [&.is-solo.is-on]:[background:linear-gradient(#7dffaf,#2fbf6a)] [&&]:[&.is-rig.is-on]:text-[#ffc44d] is-${kind} ${on ? 'is-on' : ''}`}
      aria-pressed={on}
      aria-label={title}
      title={title}
      onClick={onClick}
    >
      <svg viewBox="0 0 12 12" width="12" height="12" aria-hidden="true">
        {children}
      </svg>
    </button>
  );
}

function HeadMeter({ peak }: { peak: number }) {
  const db = peak > 0 ? 20 * Math.log10(peak) : -100;
  const pct = Math.max(0, Math.min(100, ((db + 60) / 66) * 100));
  return (
    <div
      className="flex-none w-5 h-34 rounded-[2px] bg-[#050506] overflow-hidden flex items-end [box-shadow:inset_0_1px_2px_#000] [&_span]:w-full [&_span]:[background:linear-gradient(0deg,#1f8f48,#5fd474_70%,#e8c547)] [&_span]:[transition:height_0.05s_linear] [&_span.is-clip]:[background:var(--danger)]"
      aria-hidden="true"
    >
      <span className={db > -0.1 ? 'is-clip' : ''} style={{ height: `${pct}%` }} />
    </div>
  );
}
