// The back of a rack, as seen through one empty bay: a plain dark panel, and
// the connector a unit plugs into.
const PINS = 17;

export function BayBoard() {
  return (
    <svg className="bay-board" viewBox="0 0 190 500" preserveAspectRatio="none" aria-hidden="true">
      <defs>
        <linearGradient id="bay-screw" x1="0" y1="0" x2="1" y2="1">
          <stop offset="0" stopColor="#d9d4cb" />
          <stop offset="0.5" stopColor="#8d8982" />
          <stop offset="1" stopColor="#45433f" />
        </linearGradient>
        <linearGradient id="bay-socket" x1="0" y1="0" x2="1" y2="0">
          <stop offset="0" stopColor="#0a0706" />
          <stop offset="0.3" stopColor="#33231b" />
          <stop offset="0.7" stopColor="#291b15" />
          <stop offset="1" stopColor="#080505" />
        </linearGradient>
      </defs>
      <rect width="190" height="500" fill="#1f2023" />
      {/* The connector: a long two-row socket held by a screw at each end. */}
      <rect x="79" y="98" width="38" height="318" rx="16" fill="#000" opacity="0.5" />
      <rect x="83" y="112" width="24" height="280" rx="2" fill="url(#bay-socket)" stroke="#000" strokeWidth="1.2" />
      <path d="M95 128v248" stroke="#000" strokeWidth="5" opacity="0.6" />
      {Array.from({ length: PINS }, (_, i) => (
        <g key={i}>
          <circle cx="89" cy={134 + i * 14.75} r="1.9" fill="#77706a" />
          <circle cx="101" cy={134 + i * 14.75} r="2.5" fill="#bdb6ab" />
        </g>
      ))}
      {[108, 396].map((y) => (
        <g key={y}>
          <circle cx="95" cy={y + 1.5} r="12" fill="#000" opacity="0.7" />
          <circle cx="95" cy={y} r="10.5" fill="url(#bay-screw)" stroke="#000" strokeWidth="1" />
          <circle cx="95" cy={y} r="4.6" fill="#0b0a09" />
        </g>
      ))}
    </svg>
  );
}
