// Song tone match: choose a recording of a guitar, and OpenRig picks the amp,
// cab and settings that come closest. The match is on the rig when it is
// shown, so it can be played while the window says how close it is.
import { useState } from 'react';
import type { ToneMatchEvent } from '../bridge/types';
import { Modal } from '../components/Modal';
import { useRig } from '../state/rig';
import { curvePath } from '../state/toneCurve';
import { againToneMatch, closeToneMatch, startToneMatch, useToneMatch } from '../state/toneMatch';
import { btnClass, modalMessageClass } from '../ui/classes';

const choiceClass = `
  flex items-start gap-10 w-full py-10 px-12 text-left rounded-[7px] [border:1px_solid_#000] [background:var(--well)] text-ink cursor-pointer [transition:border-color_0.15s]
  hover:not-disabled:border-[#5a4511] [&.is-on]:border-[#a8741c] [&.is-on]:[background:rgba(246,166,35,0.13)] disabled:opacity-50 disabled:cursor-default`;

function Choice({ on, title, detail, disabled, onChoose }: { on: boolean; title: string; detail: string; disabled?: boolean; onChoose: () => void }) {
  return (
    <button type="button" role="radio" aria-checked={on} disabled={disabled} title={title} className={`${choiceClass} ${on ? 'is-on' : ''}`} onClick={onChoose}>
      <span className={`flex-none mt-3 size-12 rounded-[50%] [border:1px_solid_#7f838b] ${on ? '[box-shadow:inset_0_0_0_2px_#18191d] bg-path' : ''}`} />
      <span className="flex flex-col gap-2">
        <span className="font-semibold">{title}</span>
        <span className="text-[12px] leading-[1.45] text-[#a9a59c] text-pretty">{detail}</span>
      </span>
    </button>
  );
}

function Start({
  samePart,
  onChange,
  playedSeconds,
  standalone,
}: {
  samePart: boolean;
  onChange: (v: boolean) => void;
  playedSeconds: number;
  standalone: boolean;
}) {
  return (
    <>
      <p className={modalMessageClass}>
        Choose a recording of <strong>an electric guitar on its own</strong>. OpenRig tries its amps and cabs and sets up the closest one. Drums, bass or
        singing in the recording throw it off. Echo and reverb aren&rsquo;t matched: add those yourself.
      </p>
      {standalone && (
        <div className="flex flex-col gap-6 mt-14" role="radiogroup" aria-label="Playing to compare with">
          <Choice
            on={samePart}
            title="I just played the same part"
            detail={
              playedSeconds > 0
                ? `Closest. Uses the last ${Math.round(playedSeconds)} seconds you played, and adds an EQ for what's left.`
                : 'Closest, but play the part first: at least three seconds of it, then open this again.'
            }
            disabled={playedSeconds <= 0}
            onChoose={() => onChange(true)}
          />
          <Choice
            on={!samePart}
            title="Compare with example playing"
            detail="Uses recordings that come with OpenRig, choosing the notes nearest to your recording."
            onChoose={() => onChange(false)}
          />
        </div>
      )}
      <p className="mt-12 mb-0 text-[12px] text-[#a9a59c]">Everything runs on this computer. Your rig is replaced; Undo brings it back.</p>
    </>
  );
}

function Working({ match }: { match: ToneMatchEvent & { state: 'working' } }) {
  const percent = Math.round(match.progress * 100);
  return (
    <>
      <p className={modalMessageClass}>
        Trying amps and cabs against <strong className="[overflow-wrap:anywhere]">{match.file}</strong>
      </p>
      <div
        className="mt-14 h-8 rounded-[4px] overflow-hidden [background:var(--well)] [box-shadow:var(--recess)]"
        role="progressbar"
        aria-label="Tone match"
        aria-valuemin={0}
        aria-valuemax={100}
        aria-valuenow={percent}
      >
        <div className="h-full bg-path [transition:width_0.15s_linear]" style={{ width: `${percent}%` }} />
      </div>
    </>
  );
}

// In dB. Guitar through a real amp comes out at 4 or less, noise at 11.
const FAR_OFF = 6;

const WIDTH = 480;
const HEIGHT = 130;
const RANGE = 30; // dB either side

function Curves({ recording, rig }: { recording: number[]; rig: number[] }) {
  // 100 Hz to 10 kHz, evenly spaced by octave.
  const marks = [
    [200, '200'],
    [500, '500'],
    [1000, '1k'],
    [2000, '2k'],
    [5000, '5k'],
  ] as const;
  return (
    <figure className="m-0 mt-14">
      <svg
        viewBox={`0 0 ${WIDTH} ${HEIGHT + 16}`}
        className="block w-full rounded-[6px] [background:var(--well)] [box-shadow:var(--recess)]"
        role="img"
        aria-label="The tone of the recording and of the rig, from low to high"
      >
        {marks.map(([hz, label]) => {
          const x = (Math.log10(hz / 100) / 2) * WIDTH;
          return (
            <g key={hz}>
              <line x1={x} x2={x} y1={0} y2={HEIGHT} stroke="rgba(255,255,255,0.06)" />
              <text x={x} y={HEIGHT + 11} textAnchor="middle" fontSize="9" fill="#7f838b">
                {label}
              </text>
            </g>
          );
        })}
        <path d={curvePath(recording, WIDTH, HEIGHT, RANGE)} fill="none" stroke="#7fb8ff" strokeWidth="2" strokeLinejoin="round" />
        <path d={curvePath(rig, WIDTH, HEIGHT, RANGE)} fill="none" stroke="#f2c14e" strokeWidth="2" strokeLinejoin="round" />
      </svg>
      <figcaption className="flex gap-16 mt-6 text-[12px] text-[#a9a59c]">
        <span className="flex items-center gap-6">
          <span className="w-14 h-2 bg-[#7fb8ff]" /> Recording
        </span>
        <span className="flex items-center gap-6">
          <span className="w-14 h-2 bg-[#f2c14e]" /> Your rig
        </span>
      </figcaption>
    </figure>
  );
}

function Found({ match }: { match: ToneMatchEvent & { state: 'done' } }) {
  return (
    <>
      <p className={modalMessageClass}>
        <strong>{match.amp}</strong> with Gain at {match.gain}, into <strong>{match.cab}</strong>
        {match.eq && (
          <>
            , with a <strong>Graphic EQ</strong>
          </>
        )}
        . It&rsquo;s on your rig now, so play and compare.
      </p>
      <Curves recording={match.recording} rig={match.rig} />
      <p className="mt-10 mb-0 text-[12px] leading-[1.5] text-[#a9a59c] text-pretty">
        On average the tone is <b className="text-[#f1ede4] tabular-nums">{match.difference.toFixed(1)} dB</b> from the recording
        {match.difference > FAR_OFF ? (
          <>. That&rsquo;s far off: is it an electric guitar on its own?</>
        ) : (
          <>{match.eq ? '.' : ', part of which is the notes being different.'} It&rsquo;s a starting point: finish it by ear.</>
        )}
      </p>
    </>
  );
}

export function ToneMatchDialog() {
  const rig = useRig();
  const { open, match, playedSeconds } = useToneMatch();
  const [wanted, setWanted] = useState(false);
  if (!open) return null;
  const samePart = wanted && playedSeconds > 0;
  const undo = () => {
    rig.undo();
    closeToneMatch();
  };
  const buttons = {
    start: (
      <>
        <button type="button" className={btnClass} onClick={closeToneMatch}>
          Cancel
        </button>
        <button type="button" className={`${btnClass} is-accent`} onClick={() => void startToneMatch(samePart)}>
          Choose a recording…
        </button>
      </>
    ),
    working: (
      <button type="button" className={btnClass} onClick={closeToneMatch}>
        Stop
      </button>
    ),
    failed: (
      <button type="button" className={`${btnClass} is-accent`} onClick={againToneMatch}>
        Back
      </button>
    ),
    done: (
      <>
        <button type="button" className={btnClass} onClick={undo}>
          Go back to my rig
        </button>
        <button type="button" className={`${btnClass} is-accent`} onClick={closeToneMatch}>
          Keep it
        </button>
      </>
    ),
  };
  return (
    <Modal title="Match a recording" width={520} onClose={closeToneMatch} footer={buttons[match?.state ?? 'start']}>
      {!match && <Start samePart={samePart} onChange={setWanted} playedSeconds={playedSeconds} standalone={rig.rig?.isStandalone ?? false} />}
      {match?.state === 'working' && <Working match={match} />}
      {match?.state === 'failed' && <p className={modalMessageClass}>{match.error}</p>}
      {match?.state === 'done' && <Found match={match} />}
    </Modal>
  );
}
