// The knobs, the flip switch and the footswitch, drawn: each finish is a small technical drawing of a real kind
// of knob (skirted and fluted, knurled chrome, ribbed pedal, chicken-head,
// anodised rack), not of any maker's part. The grip and the mark turn; the
// light and the metal's sheen stay where the room's light is.
import type { ReactNode } from 'react';

export type DrawnKnob = 'amp' | 'cream' | 'pedal' | 'chrome' | 'rack';

// Gradients every knob and switch shares. Mounted once (App), sized zero.
export function KnobDefs() {
  return (
    <svg className="knob-defs" width="0" height="0" aria-hidden="true" focusable="false">
      <defs>
        {/* Light from the upper left, shade to the lower right: laid over turning parts. */}
        <linearGradient id="kd-light" x1="0.15" y1="0.1" x2="0.85" y2="0.9">
          <stop offset="0" stopColor="#fff" stopOpacity="0.34" />
          <stop offset="0.45" stopColor="#fff" stopOpacity="0" />
          <stop offset="0.55" stopColor="#000" stopOpacity="0" />
          <stop offset="1" stopColor="#000" stopOpacity="0.5" />
        </linearGradient>
        <linearGradient id="kd-light-soft" x1="0.15" y1="0.1" x2="0.85" y2="0.9">
          <stop offset="0" stopColor="#fff" stopOpacity="0.16" />
          <stop offset="0.5" stopColor="#fff" stopOpacity="0" />
          <stop offset="1" stopColor="#000" stopOpacity="0.35" />
        </linearGradient>
        <radialGradient id="kd-black" cx="0.4" cy="0.32" r="0.8">
          <stop offset="0" stopColor="#3b3c40" />
          <stop offset="0.55" stopColor="#1a1b1d" />
          <stop offset="1" stopColor="#050506" />
        </radialGradient>
        <radialGradient id="kd-grip" cx="0.42" cy="0.36" r="0.75">
          <stop offset="0" stopColor="#4a4b50" />
          <stop offset="0.6" stopColor="#242528" />
          <stop offset="1" stopColor="#0b0b0c" />
        </radialGradient>
        <radialGradient id="kd-skirt" cx="0.5" cy="0.5" r="0.5">
          <stop offset="0.7" stopColor="#232426" />
          <stop offset="0.86" stopColor="#3a3b3f" />
          <stop offset="0.94" stopColor="#17181a" />
          <stop offset="1" stopColor="#040405" />
        </radialGradient>
        <radialGradient id="kd-chrome-base" cx="0.5" cy="0.5" r="0.5">
          <stop offset="0.72" stopColor="#6d7178" />
          <stop offset="0.9" stopColor="#c9ccd1" />
          <stop offset="1" stopColor="#3c3f44" />
        </radialGradient>
        <radialGradient id="kd-dome" cx="0.36" cy="0.28" r="0.75">
          <stop offset="0" stopColor="#fff" stopOpacity="0.95" />
          <stop offset="0.22" stopColor="#fff" stopOpacity="0.25" />
          <stop offset="0.6" stopColor="#000" stopOpacity="0" />
          <stop offset="1" stopColor="#000" stopOpacity="0.45" />
        </radialGradient>
        <radialGradient id="kd-anodised" cx="0.5" cy="0.5" r="0.5">
          <stop offset="0.7" stopColor="#1c1e22" />
          <stop offset="0.88" stopColor="#3d4047" />
          <stop offset="1" stopColor="#0a0b0c" />
        </radialGradient>
        <linearGradient id="kd-ivory" x1="0" x2="1" y1="0" y2="0">
          <stop offset="0" stopColor="#9c8f6c" />
          <stop offset="0.2" stopColor="#e6dbbb" />
          <stop offset="0.5" stopColor="#fffbea" />
          <stop offset="0.8" stopColor="#dccfa9" />
          <stop offset="1" stopColor="#857955" />
        </linearGradient>
        <radialGradient id="kd-nut" cx="0.4" cy="0.35" r="0.7">
          <stop offset="0" stopColor="#e3e5e8" />
          <stop offset="0.6" stopColor="#8b8f96" />
          <stop offset="1" stopColor="#34363a" />
        </radialGradient>
        <radialGradient id="kd-dish" cx="0.5" cy="0.5" r="0.5">
          <stop offset="0" stopColor="#000" stopOpacity="0.55" />
          <stop offset="0.7" stopColor="#000" stopOpacity="0.15" />
          <stop offset="1" stopColor="#fff" stopOpacity="0.25" />
        </radialGradient>
        {/* Flip switch. */}
        <radialGradient id="sw-washer" cx="0.4" cy="0.32" r="0.75">
          <stop offset="0" stopColor="#f4f5f6" />
          <stop offset="0.55" stopColor="#9a9fa6" />
          <stop offset="1" stopColor="#3f4247" />
        </radialGradient>
        <linearGradient id="sw-face" x1="0.2" y1="0" x2="0.8" y2="1">
          <stop offset="0" stopColor="#eceef0" />
          <stop offset="0.5" stopColor="#a9aeb5" />
          <stop offset="1" stopColor="#6a6e75" />
        </linearGradient>
        <radialGradient id="sw-bushing" cx="0.42" cy="0.36" r="0.7">
          <stop offset="0" stopColor="#dfe2e5" />
          <stop offset="0.7" stopColor="#7c8188" />
          <stop offset="1" stopColor="#2e3034" />
        </radialGradient>
        <radialGradient id="sw-well" cx="0.5" cy="0.6" r="0.6">
          <stop offset="0" stopColor="#2a2b2e" />
          <stop offset="1" stopColor="#000" />
        </radialGradient>
        <linearGradient id="sw-bat" x1="0" x2="1" y1="0" y2="0">
          <stop offset="0" stopColor="#4d5157" />
          <stop offset="0.22" stopColor="#c4c8cd" />
          <stop offset="0.42" stopColor="#ffffff" />
          <stop offset="0.62" stopColor="#b3b7bd" />
          <stop offset="0.85" stopColor="#6c7077" />
          <stop offset="1" stopColor="#2f3236" />
        </linearGradient>
        {/* The bat leans toward the eye: darker where it meets the bushing. */}
        <linearGradient id="sw-bat-depth" x1="0" x2="0" y1="0" y2="1">
          <stop offset="0" stopColor="#000" stopOpacity="0" />
          <stop offset="0.6" stopColor="#000" stopOpacity="0.08" />
          <stop offset="1" stopColor="#000" stopOpacity="0.6" />
        </linearGradient>
        <radialGradient id="sw-tip" cx="0.5" cy="0.5" r="0.5">
          <stop offset="0" stopColor="#fff" stopOpacity="0.95" />
          <stop offset="1" stopColor="#fff" stopOpacity="0" />
        </radialGradient>
        {/* Footswitch. */}
        <radialGradient id="fs-dome" cx="0.4" cy="0.3" r="0.8">
          <stop offset="0" stopColor="#ffffff" />
          <stop offset="0.25" stopColor="#dfe2e5" />
          <stop offset="0.6" stopColor="#8f949b" />
          <stop offset="0.85" stopColor="#4d5056" />
          <stop offset="1" stopColor="#787c83" />
        </radialGradient>
        <radialGradient id="fs-collar" cx="0.5" cy="0.5" r="0.5">
          <stop offset="0.74" stopColor="#141516" />
          <stop offset="0.86" stopColor="#9a9fa6" />
          <stop offset="0.94" stopColor="#e9ebed" />
          <stop offset="1" stopColor="#50535a" />
        </radialGradient>
        <filter id="sw-blur" x="-50%" y="-50%" width="200%" height="200%">
          <feGaussianBlur stdDeviation="1.6" />
        </filter>
      </defs>
    </svg>
  );
}

// A round edge of `count` lobes: a fluted grip seen from above.
function fluted(count: number, radius: number, lobe: number) {
  let d = '';
  for (let i = 0; i <= count; i++) {
    const a = (i / count) * Math.PI * 2 - Math.PI / 2;
    const x = (50 + radius * Math.cos(a)).toFixed(2);
    const y = (50 + radius * Math.sin(a)).toFixed(2);
    d += i === 0 ? `M${x} ${y}` : ` A${lobe} ${lobe} 0 0 1 ${x} ${y}`;
  }
  return `${d} Z`;
}
const ampGrip = fluted(10, 33.5, 11.5);
// A pointer knob: a round hub drawn out to a point one way and a short tail the other.
const chickenHead =
  'M50 1 C52.5 1 54.5 4 56 10 L61.5 31 C68.5 35 72.5 42 72.5 50 C72.5 57.5 69 63.5 63 67.5 L60.5 78 C59.8 82 56 84 50 84 C44 84 40.2 82 39.5 78 L37 67.5 C31 63.5 27.5 57.5 27.5 50 C27.5 42 31.5 35 38.5 31 L44 10 C45.5 4 47.5 1 50 1 Z';

// `size` is the knob's width on screen: the mark is never thinner than 3px.
export function KnobArt({ look, angle, size }: { look: DrawnKnob; angle: number; size: number }) {
  const turn = `rotate(${angle} 50 50)`;
  const mark = Math.max(3.4, 300 / Math.max(size, 20));
  let under: ReactNode;
  let over: ReactNode;

  if (look === 'amp') {
    under = (
      <>
        {/* The skirt, with a ring of index ticks that turns with it. */}
        <circle cx="50" cy="50" r="49.5" fill="url(#kd-skirt)" />
        <circle cx="50" cy="50" r="49" fill="none" stroke="#000" strokeWidth="1" />
        <g transform={turn}>
          <circle
            cx="50"
            cy="50"
            r="43.5"
            fill="none"
            stroke="rgba(255,255,255,0.3)"
            strokeWidth="3.2"
            strokeDasharray="0.9 8.21"
            transform="rotate(-0.6 50 50)"
          />
          <path d={ampGrip} fill="rgba(0,0,0,0.55)" transform="translate(1.4 2.2)" />
          <path d={ampGrip} fill="url(#kd-grip)" stroke="#000" strokeWidth="1" />
          <path d={ampGrip} fill="none" stroke="rgba(255,255,255,0.3)" strokeWidth="0.9" transform="translate(-0.5 -0.7)" />
        </g>
        <circle cx="50" cy="50" r="38" fill="url(#kd-light-soft)" />
        <circle cx="50" cy="50" r="49" fill="url(#kd-light-soft)" opacity="0.7" />
        <circle cx="50" cy="50" r="25" fill="#050505" />
      </>
    );
    over = (
      <>
        <circle cx="50" cy="50" r="23" fill="none" stroke="rgba(0,0,0,0.75)" strokeWidth="1.6" />
        <circle cx="50" cy="50" r="15" fill="none" stroke="rgba(0,0,0,0.14)" strokeWidth="0.6" />
        <circle cx="50" cy="50" r="8" fill="none" stroke="rgba(0,0,0,0.14)" strokeWidth="0.6" />
        <circle cx="50" cy="50" r="2.2" fill="rgba(0,0,0,0.45)" />
        <g transform={turn}>
          <line x1="50" y1="3.5" x2="50" y2="24" stroke="#000" strokeWidth={mark + 2.4} strokeLinecap="round" />
          <line x1="50" y1="3.5" x2="50" y2="24" stroke="#fff6dc" strokeWidth={mark} strokeLinecap="round" />
          <line x1="50" y1="29" x2="50" y2="41" stroke="rgba(0,0,0,0.6)" strokeWidth="1.6" strokeLinecap="round" />
        </g>
      </>
    );
  } else if (look === 'chrome') {
    under = (
      <>
        <circle cx="50" cy="50" r="49.5" fill="url(#kd-chrome-base)" />
        <g transform={turn}>
          {/* Straight knurling round the skirt. */}
          <circle cx="50" cy="50" r="44.5" fill="none" stroke="rgba(20,21,23,0.8)" strokeWidth="9" strokeDasharray="1.55 1.556" />
          <circle cx="50" cy="50" r="44.5" fill="none" stroke="rgba(255,255,255,0.55)" strokeWidth="9" strokeDasharray="0.5 2.606" />
        </g>
        <circle cx="50" cy="50" r="49.5" fill="url(#kd-light)" />
        <circle cx="50" cy="50" r="49.2" fill="none" stroke="rgba(0,0,0,0.7)" strokeWidth="0.8" />
        <circle cx="50" cy="50" r="40" fill="#1a1b1d" />
      </>
    );
    over = (
      <>
        <circle cx="50" cy="50" r="38" fill="url(#kd-dome)" />
        <circle cx="50" cy="50" r="38" fill="none" stroke="rgba(0,0,0,0.55)" strokeWidth="1.2" />
        <circle cx="50" cy="50" r="36.6" fill="none" stroke="rgba(255,255,255,0.5)" strokeWidth="0.7" />
        <g transform={turn}>
          <line x1="50" y1="5" x2="50" y2="44" stroke="#fff" strokeOpacity="0.92" strokeWidth={mark + 3} strokeLinecap="round" />
          <line x1="50" y1="5" x2="50" y2="44" stroke="#0a0a0b" strokeWidth={mark} strokeLinecap="round" />
        </g>
      </>
    );
  } else if (look === 'pedal') {
    under = (
      <>
        <circle cx="50" cy="50" r="49.5" fill="#050505" />
        <g transform={turn}>
          {/* Coarse ribs moulded into the side. */}
          <circle cx="50" cy="50" r="45" fill="none" stroke="#2c2d30" strokeWidth="9" strokeDasharray="5.2 4.225" />
          <circle cx="50" cy="50" r="45" fill="none" stroke="rgba(255,255,255,0.18)" strokeWidth="9" strokeDasharray="0.9 8.525" />
        </g>
        <circle cx="50" cy="50" r="49.5" fill="url(#kd-light-soft)" />
        <circle cx="50" cy="50" r="40.5" fill="#000" />
        <circle cx="50" cy="50" r="39" fill="url(#kd-black)" />
        <circle cx="50" cy="50" r="39" fill="none" stroke="rgba(255,255,255,0.14)" strokeWidth="0.8" />
        {/* The top is slightly dished. */}
        <circle cx="50" cy="50" r="30" fill="url(#kd-dish)" opacity="0.5" />
      </>
    );
    over = (
      <g transform={turn}>
        <line x1="50" y1="4" x2="50" y2="46" stroke="#000" strokeWidth={mark + 2.6} strokeLinecap="round" />
        <line x1="50" y1="4" x2="50" y2="46" stroke="#fff" strokeWidth={mark} strokeLinecap="round" />
      </g>
    );
  } else if (look === 'cream') {
    under = (
      <>
        {/* The pot's nut and washer under the knob. */}
        <circle cx="50" cy="50" r="30" fill="rgba(0,0,0,0.35)" />
        <circle cx="50" cy="50" r="27" fill="url(#kd-nut)" stroke="rgba(0,0,0,0.6)" strokeWidth="0.8" />
      </>
    );
    over = (
      <g transform={turn}>
        <path d={chickenHead} fill="rgba(0,0,0,0.45)" transform="translate(1.6 2.4)" />
        <path d={chickenHead} fill="url(#kd-ivory)" stroke="#4b4230" strokeWidth="1" />
        {/* The ridge along the top, and the line filled into it. */}
        <path d="M50 5 L54 30 L55.5 66 L54 80 L46 80 L44.5 66 L46 30 Z" fill="rgba(255,255,255,0.4)" />
        <circle cx="50" cy="50" r="19" fill="none" stroke="rgba(0,0,0,0.16)" strokeWidth="1" />
        <line x1="50" y1="7" x2="50" y2="48" stroke="#fffbea" strokeOpacity="0.9" strokeWidth={Math.min(mark, 5) + 2} strokeLinecap="round" />
        <line x1="50" y1="7" x2="50" y2="48" stroke="#16100a" strokeWidth={Math.min(mark, 5)} strokeLinecap="round" />
        {/* The set screw's hole in the tail. */}
        <circle cx="50" cy="75" r="2.4" fill="#1a1509" stroke="rgba(255,255,255,0.35)" strokeWidth="0.5" />
      </g>
    );
  } else {
    under = (
      <>
        <circle cx="50" cy="50" r="49.5" fill="url(#kd-anodised)" />
        <g transform={turn}>
          {/* Diamond knurl: two cuts crossing. */}
          <circle cx="50" cy="50" r="44" fill="none" stroke="rgba(0,0,0,0.65)" strokeWidth="10" strokeDasharray="1.1 1.203" />
          <circle cx="50" cy="50" r="41.5" fill="none" stroke="rgba(255,255,255,0.2)" strokeWidth="4" strokeDasharray="0.6 1.573" />
          <circle cx="50" cy="50" r="46.5" fill="none" stroke="rgba(255,255,255,0.2)" strokeWidth="4" strokeDasharray="0.6 1.834" />
        </g>
        <circle cx="50" cy="50" r="49.5" fill="url(#kd-light-soft)" />
        <circle cx="50" cy="50" r="49.2" fill="none" stroke="#000" strokeWidth="0.9" />
        <circle cx="50" cy="50" r="38" fill="#050506" />
      </>
    );
    over = (
      <>
        <circle cx="50" cy="50" r="36" fill="none" stroke="rgba(255,255,255,0.22)" strokeWidth="0.8" />
        <circle cx="50" cy="50" r="27" fill="none" stroke="rgba(0,0,0,0.3)" strokeWidth="0.7" />
        <circle cx="50" cy="50" r="18" fill="none" stroke="rgba(0,0,0,0.3)" strokeWidth="0.7" />
        <g transform={turn}>
          <line x1="50" y1="3" x2="50" y2="38" stroke="#000" strokeWidth={mark + 2.6} strokeLinecap="round" />
          <line className="knob__inlay" x1="50" y1="3" x2="50" y2="38" strokeWidth={mark} strokeLinecap="round" />
        </g>
      </>
    );
  }

  return (
    <span className="knob__art" aria-hidden="true">
      <span className="knob__shadow" />
      <svg className="knob__svg" viewBox="0 0 100 100">
        {under}
      </svg>
      <span className="knob__sheen" />
      <svg className="knob__svg" viewBox="0 0 100 100">
        {over}
      </svg>
    </span>
  );
}

// A bat-handle flip switch seen from the front: dress washer, hex nut,
// threaded bushing, and the bat, which is one group that flips about its
// pivot (styles.css), so the handle, its shading and its shadow can't part.
const hexAt = (cx: number, cy: number, r: number) =>
  Array.from({ length: 6 }, (_, i) => {
    const a = (i * Math.PI) / 3;
    return `${(cx + r * Math.cos(a)).toFixed(2)},${(cy + r * Math.sin(a)).toFixed(2)}`;
  });
const hex = (r: number) => hexAt(26, 44, r);
const nutOuter = hex(17.5);
const nutInner = hex(14.2);
// Each chamfer of the nut catches a different amount of light.
const chamferLight = ['#6e7279', '#4a4d52', '#7d8188', '#dfe2e5', '#fbfbfc', '#c3c7cc'];
const bat = 'M22.6 44 L20.2 13 C20.2 4.5 31.8 4.5 31.8 13 L29.4 44 Z';

export function ToggleArt() {
  return (
    <svg className="toggle__art" viewBox="0 0 52 88" aria-hidden="true">
      <ellipse cx="28.5" cy="48" rx="21" ry="20" fill="rgba(0,0,0,0.55)" filter="url(#sw-blur)" />
      <circle cx="26" cy="44" r="21" fill="url(#sw-washer)" stroke="rgba(0,0,0,0.65)" strokeWidth="0.8" />
      <circle cx="26" cy="44" r="19.4" fill="none" stroke="rgba(0,0,0,0.25)" strokeWidth="0.6" />
      {nutOuter.map((point, i) => (
        <polygon key={i} points={`${point} ${nutOuter[(i + 1) % 6]} ${nutInner[(i + 1) % 6]} ${nutInner[i]}`} fill={chamferLight[i]} />
      ))}
      <polygon points={nutOuter.join(' ')} fill="none" stroke="rgba(0,0,0,0.7)" strokeWidth="0.8" strokeLinejoin="round" />
      <polygon points={nutInner.join(' ')} fill="url(#sw-face)" stroke="rgba(255,255,255,0.45)" strokeWidth="0.5" />
      <circle cx="26" cy="44" r="10.6" fill="url(#sw-bushing)" stroke="rgba(0,0,0,0.6)" strokeWidth="0.8" />
      <circle cx="26" cy="44" r="8.9" fill="none" stroke="rgba(0,0,0,0.3)" strokeWidth="0.6" />
      <circle cx="26" cy="44" r="7.6" fill="none" stroke="rgba(255,255,255,0.4)" strokeWidth="0.5" />
      <circle cx="26" cy="44" r="6.4" fill="url(#sw-well)" />
      <g transform="translate(2.6 3.4)">
        <g className="toggle__flip">
          <path d={bat} fill="rgba(0,0,0,0.5)" filter="url(#sw-blur)" />
        </g>
      </g>
      <g className="toggle__flip">
        <path d={bat} fill="url(#sw-bat)" stroke="rgba(0,0,0,0.75)" strokeWidth="0.8" strokeLinejoin="round" />
        <path d={bat} fill="url(#sw-bat-depth)" />
        <path d="M21.6 14 C21.6 7.5 30.4 7.5 30.4 14" fill="none" stroke="rgba(255,255,255,0.55)" strokeWidth="0.8" />
      </g>
      {/* The glint on the bat's rounded end stays on its upper left, whichever way it's thrown. */}
      <ellipse className="toggle__glint" cx="24.4" cy="11.6" rx="2.6" ry="3.2" fill="url(#sw-tip)" />
    </svg>
  );
}

// A stomp footswitch from above: washer, hex nut, a collar, and the domed
// plunger, which sinks into the collar while it's held (styles.css).
const footOuter = hexAt(52, 52, 49);
const footInner = hexAt(52, 52, 42.5);

export function FootswitchArt() {
  return (
    <svg className="footswitch__art" viewBox="0 0 104 104" aria-hidden="true">
      <ellipse cx="55" cy="58" rx="47" ry="45" fill="rgba(0,0,0,0.6)" filter="url(#sw-blur)" />
      {footOuter.map((point, i) => (
        <polygon key={i} points={`${point} ${footOuter[(i + 1) % 6]} ${footInner[(i + 1) % 6]} ${footInner[i]}`} fill={chamferLight[i]} />
      ))}
      <polygon points={footOuter.join(' ')} fill="none" stroke="rgba(0,0,0,0.75)" strokeWidth="1" strokeLinejoin="round" />
      <polygon points={footInner.join(' ')} fill="url(#sw-face)" stroke="rgba(255,255,255,0.5)" strokeWidth="0.7" />
      <circle cx="52" cy="52" r="35" fill="url(#fs-collar)" stroke="rgba(0,0,0,0.6)" strokeWidth="0.8" />
      <circle cx="52" cy="52" r="27" fill="#050506" />
      <g className="footswitch__plunger">
        <circle cx="52" cy="52" r="25.5" fill="url(#fs-dome)" stroke="rgba(0,0,0,0.7)" strokeWidth="0.8" />
        <circle cx="52" cy="52" r="24" fill="none" stroke="rgba(255,255,255,0.45)" strokeWidth="0.7" />
        {/* The window's reflection on the dome, and the bounce light under it. */}
        <path d="M33.5 45 C36 34.5 45 29 54 29.5 C46 33 39 38.5 36.5 47 Z" fill="rgba(255,255,255,0.85)" />
        <path d="M38 67 C46 74 59 74 67 66" fill="none" stroke="rgba(255,255,255,0.35)" strokeWidth="1.6" strokeLinecap="round" />
      </g>
    </svg>
  );
}

// Thumbnail knobs for the chain strip and gear browser: each finish cut down
// to what survives at 7 px (its outline, its top, its mark).
const MINI_ANGLES = [-40, 25, -100, 60, 0, 110];

export function MiniKnob({ look, index, className }: { look: DrawnKnob | 'flat'; index: number; className?: string }) {
  const turn = `rotate(${MINI_ANGLES[index % MINI_ANGLES.length]} 10 10)`;
  let art: ReactNode;
  if (look === 'chrome') {
    art = (
      <>
        <circle cx="10" cy="10" r="9.4" fill="url(#kd-chrome-base)" />
        <circle cx="10" cy="10" r="7.2" fill="#c3c7cc" />
        <circle cx="10" cy="10" r="7.2" fill="url(#kd-dome)" />
        <line x1="10" y1="1.5" x2="10" y2="9" stroke="#0a0a0b" strokeWidth="2.6" strokeLinecap="round" transform={turn} />
      </>
    );
  } else if (look === 'cream') {
    art = (
      <>
        <circle cx="10" cy="10" r="5.6" fill="url(#kd-nut)" />
        <g transform={turn}>
          <path d={chickenHead} fill="url(#kd-ivory)" stroke="#4b4230" strokeWidth="4" transform="scale(0.2)" />
          <line x1="10" y1="2" x2="10" y2="9.5" stroke="#16100a" strokeWidth="1.8" strokeLinecap="round" />
        </g>
      </>
    );
  } else if (look === 'amp') {
    art = (
      <>
        <circle cx="10" cy="10" r="9.4" fill="url(#kd-skirt)" />
        <circle cx="10" cy="10" r="6.6" fill="url(#kd-grip)" stroke="#000" strokeWidth="0.6" />
        <circle cx="10" cy="10" r="4.2" fill="url(#kd-nut)" />
        <line x1="10" y1="1.2" x2="10" y2="5.5" stroke="#fff6dc" strokeWidth="2.4" strokeLinecap="round" transform={turn} />
      </>
    );
  } else if (look === 'rack') {
    art = (
      <>
        <circle cx="10" cy="10" r="9.4" fill="url(#kd-anodised)" />
        <circle cx="10" cy="10" r="6.8" fill="url(#kd-grip)" />
        <line className="knob__inlay" x1="10" y1="1.5" x2="10" y2="8" strokeWidth="2.4" strokeLinecap="round" transform={turn} />
      </>
    );
  } else {
    art = (
      <>
        <circle cx="10" cy="10" r="9.4" fill="#050505" />
        <circle cx="10" cy="10" r="9.4" fill="none" stroke="#2c2d30" strokeWidth="2" strokeDasharray="2 1.7" />
        <circle cx="10" cy="10" r="7.4" fill="url(#kd-black)" />
        <line x1="10" y1="1.5" x2="10" y2="9" stroke="#fff" strokeWidth="2.4" strokeLinecap="round" transform={turn} />
      </>
    );
  }
  return (
    <svg className={`mini__knob${className ? ` ${className}` : ''}`} viewBox="0 0 20 20" aria-hidden="true">
      {art}
    </svg>
  );
}

export function MiniFootswitch() {
  const outer = hexAt(10, 10, 9.6);
  return (
    <svg className="mini__switch" viewBox="0 0 20 20" aria-hidden="true">
      <polygon points={outer.join(' ')} fill="url(#sw-face)" stroke="rgba(0,0,0,0.7)" strokeWidth="0.6" strokeLinejoin="round" />
      <circle cx="10" cy="10" r="6.4" fill="#0a0a0b" />
      <circle cx="10" cy="10" r="5.6" fill="url(#fs-dome)" />
    </svg>
  );
}
