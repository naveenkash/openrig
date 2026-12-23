// The cab room's microphones: a close mic in its clip on a boom stand, and the
// room's pair hung from a stereo bar. The mics and the stand's fittings are
// pictures (tools/gearart/mics.py); the tubes and cables between them, whose
// lengths change with the mic's place, are drawn here.
import { useId } from 'react';
import { artUrl } from '../components/art';
import { micBodies, micLooks, type MicLook } from './mics';

// A tube's shine across its width.
function Tube({ id }: { id: string }) {
  const shine: [number, string][] = [
    [0, '#0b0b0c'],
    [18, '#2b2c2f'],
    [32, '#8d9096'],
    [40, '#d4d6d9'],
    [52, '#6a6d72'],
    [74, '#222326'],
    [100, '#08080a'],
  ];
  return (
    <linearGradient id={id} x1="0" x2="1" y1="0" y2="0">
      {shine.map(([at, colour]) => (
        <stop key={at} offset={`${at}%`} stopColor={colour} />
      ))}
    </linearGradient>
  );
}

const Picture = ({ name, x, y, width, height }: { name: string; x: number; y: number; width: number; height: number }) => (
  <image href={artUrl(name)} x={x} y={y} width={width} height={height} />
);

function Cable({ d, width = 4 }: { d: string; width?: number }) {
  return (
    <>
      <path d={d} fill="none" stroke="#0a0a0b" strokeWidth={width} strokeLinecap="round" strokeLinejoin="round" />
      <path
        d={d}
        fill="none"
        stroke="rgba(255,255,255,0.16)"
        strokeWidth={width * 0.22}
        strokeLinecap="round"
        transform={`translate(${-width * 0.2} ${-width * 0.1})`}
      />
    </>
  );
}

// A mic on its own, in its clip, for a list.
export function MicThumb({ index }: { index: number }) {
  return (
    <svg viewBox="-34 -52 68 190" aria-hidden="true">
      <MicArt look={micLooks[index] ?? 'dynamic'} />
    </svg>
  );
}

// One close mic on the end of its boom (with no `boom`, the mic alone), as a group for the scene's svg. It
// points up the page: the capsule is at the origin and the boom runs down for `boom` units, to the stand's clamp.
export function MicArt({ look, boom }: { look: MicLook; boom?: number }) {
  const shine = useId().replace(/:/g, '');
  const { tail } = micBodies[look];
  return (
    <g>
      {boom !== undefined && (
        <>
          <defs>
            <Tube id={shine} />
          </defs>
          <rect x="-3.5" y={tail - 14} width="7" height={Math.max(0, boom - tail + 14)} fill={`url(#${shine})`} />
          {/* The cable: out of the connector, looped once, then tied along the boom. */}
          <Cable
            d={`M0 ${tail + 26} C 2 ${tail + 44}, 16 ${tail + 44}, 14 ${tail + 62} S 6.5 ${tail + 84}, 6.5 ${Math.min(boom - 6, tail + 104)} L 6.5 ${boom - 6}`}
          />
          {[0.45, 0.8].map((at) => {
            const y = tail + 104 + (boom - tail - 120) * at;
            return y < boom - 14 && y > tail + 100 ? (
              <rect key={at} x="-5.5" y={y} width="15" height="4" rx="1.5" fill="#0c0c0d" stroke="rgba(255,255,255,0.12)" strokeWidth="0.5" />
            ) : null;
          })}
        </>
      )}
      <Picture name={`mic.${look}`} x={-34} y={-52} width={80} height={190} />
    </g>
  );
}

// The floor stand a boom hangs from: a tripod, an upright in two sections, the clamp the boom passes
// through, and the boom's short tail with its counterweight. Drawn about the clamp at the origin; `drop` is
// how far below it the floor is, `turn` the boom's angle (degrees, as MicArt is turned).
export function StandArt({ drop, turn }: { drop: number; turn: number }) {
  const shine = useId().replace(/:/g, '');
  const fill = `url(#${shine})`;
  const mid = drop * 0.46;
  return (
    <g>
      <defs>
        <Tube id={shine} />
      </defs>
      <ellipse cx="0" cy={drop + 5} rx="70" ry="8" fill="rgba(0,0,0,0.42)" />
      <rect x="-5.5" y={mid} width="11" height={drop - mid - 22} fill={fill} />
      <rect x="-3.6" y="6" width="7.2" height={mid} fill={fill} />
      <rect x="-7.5" y={mid - 5} width="15" height="18" rx="3" fill={fill} />
      <rect x="-7.5" y={mid - 5} width="15" height="18" rx="3" fill="rgba(6,6,7,0.62)" />
      <Picture name="stand" x={-76} y={drop - 36} width={152} height={66} />
      {/* The cable, off the boom and down the upright to the floor. */}
      <Cable d={`M5 2 C 13 ${drop * 0.2}, 4 ${drop * 0.3}, 7 ${drop * 0.5} S 9 ${drop * 0.8}, 8 ${drop - 30} S 12 ${drop + 2}, 26 ${drop + 6}`} width={3.6} />
      <g transform={`rotate(${turn})`}>
        <rect x="-3.5" y="-4" width="7" height="50" fill={fill} />
        <Picture name="weight" x={-10} y={38} width={20} height={32} />
      </g>
      <Picture name="clamp" x={-20} y={-22} width={40} height={40} />
    </g>
  );
}

// The room's pair: two small condensers on a stereo bar, hung from the ceiling. Their lamps light when the room is on.
export function OverheadArt() {
  const shine = useId().replace(/:/g, '');
  const cable = (x: number, way: number) =>
    `M${x + way * 2} 40 C ${x + way * 22} 34, ${x + way * 22} 6, ${x + way * 6} 8.5 L ${170 + way * -6} 8.5 C 171 8, 173.5 4, 173.5 -6 L 173.5 -400`;
  return (
    <svg className="overheads__art" viewBox="0 0 340 120" width="340" height="120" aria-hidden="true">
      <defs>
        <Tube id={shine} />
      </defs>
      <rect x="166.5" y="-600" width="7" height="612" fill={`url(#${shine})`} />
      <Cable d={cable(81, 1)} width={2.6} />
      <Cable d={cable(259, -1)} width={2.6} />
      <g className="overheads__hung">
        <Picture name="overheads" x={0} y={0} width={340} height={124} />
      </g>
      {[
        [81, 14],
        [259, -14],
      ].map(([x, turn]) => (
        <circle key={x} className="overheads__lamp" cx={x} cy="82" r="2.3" transform={`rotate(${turn} ${x} 22)`} />
      ))}
    </svg>
  );
}
