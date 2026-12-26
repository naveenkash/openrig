// Line icons for the application frame: one 16px grid, 1.6px strokes,
// round joins, drawn in currentColor.
import type { ReactNode } from 'react';

export function Icon({ children, size = 16 }: { children: ReactNode; size?: number }) {
  return (
    <svg
      width={size}
      height={size}
      viewBox="0 0 16 16"
      fill="none"
      stroke="currentColor"
      strokeWidth="1.6"
      strokeLinecap="round"
      strokeLinejoin="round"
      aria-hidden="true"
    >
      {children}
    </svg>
  );
}

export const FolderIcon = () => (
  <Icon>
    <path d="M1.8 4.2c0-.6.5-1.1 1.1-1.1h3l1.4 1.6h5.8c.6 0 1.1.5 1.1 1.1v6.3c0 .6-.5 1.1-1.1 1.1H2.9c-.6 0-1.1-.5-1.1-1.1z" />
  </Icon>
);

export const SaveIcon = () => (
  <Icon>
    <path d="M2.5 3.3c0-.5.4-.8.8-.8h7.6l2.6 2.6v7.6c0 .4-.4.8-.8.8H3.3c-.5 0-.8-.4-.8-.8z" />
    <path d="M5 2.5v3h5v-3M5 13.5V9.5h6v4" />
  </Icon>
);

export const UndoIcon = () => (
  <Icon>
    <path d="M5.5 3 2.5 6l3 3" />
    <path d="M2.8 6h6.7a3.5 3.5 0 0 1 0 7H6" />
  </Icon>
);

export const RedoIcon = () => (
  <Icon>
    <path d="m10.5 3 3 3-3 3" />
    <path d="M13.2 6H6.5a3.5 3.5 0 0 0 0 7H10" />
  </Icon>
);

export const CopyIcon = () => (
  <Icon size={14}>
    <rect x="5.5" y="5.5" width="8" height="8" rx="1.3" />
    <path d="M10.5 3.3v-.4c0-.5-.4-.9-.9-.9H3.4c-.8 0-1.4.6-1.4 1.4v6.2c0 .5.4.9.9.9h.4" />
  </Icon>
);

export const ChevronIcon = ({ dir }: { dir: 'left' | 'right' | 'down' | 'up' }) => (
  <Icon size={dir === 'down' ? 12 : 16}>
    {dir === 'left' && <path d="M10 3.5 5.5 8l4.5 4.5" />}
    {dir === 'right' && <path d="m6 3.5 4.5 4.5L6 12.5" />}
    {dir === 'down' && <path d="m4 6 4 4 4-4" />}
    {dir === 'up' && <path d="m4 10 4-4 4 4" />}
  </Icon>
);

export const StarIcon = ({ filled }: { filled: boolean }) => (
  <svg width="14" height="14" viewBox="0 0 16 16" aria-hidden="true">
    <path
      d="m8 1.8 1.9 3.9 4.3.6-3.1 3 .7 4.3L8 11.6l-3.8 2 .7-4.3-3.1-3 4.3-.6z"
      fill={filled ? 'currentColor' : 'none'}
      stroke="currentColor"
      strokeWidth="1.3"
      strokeLinejoin="round"
    />
  </svg>
);

// Preferences: three sliders (16px grid, like the rest).
export const GearIcon = () => (
  <Icon>
    <path d="M2.5 4.5h4M9.5 4.5h4M2.5 8h7M12.5 8h1M2.5 11.5h2M7.5 11.5h6" />
    <circle cx="8" cy="4.5" r="1.5" />
    <circle cx="11" cy="8" r="1.5" />
    <circle cx="6" cy="11.5" r="1.5" />
  </Icon>
);

export const CloseIcon = () => (
  <Icon size={14}>
    <path d="m3.5 3.5 9 9M12.5 3.5l-9 9" />
  </Icon>
);

export const PowerIcon = () => (
  <Icon>
    <path d="M8 2v5.5" />
    <path d="M4.6 4.3a5.2 5.2 0 1 0 6.8 0" />
  </Icon>
);

// Two chain links: the amp and its cabinet change together.
export const LinkIcon = () => (
  <Icon>
    <path d="M6.8 9.2a2.8 2.8 0 0 0 4 0l2-2a2.8 2.8 0 0 0-4-4l-.9.9" />
    <path d="M9.2 6.800a2.8 2.8 0 0 0-4 0l-2 2a2.8 2.8 0 0 0 4 4l.9-.9" />
  </Icon>
);

export const ResetIcon = () => (
  <Icon>
    <path d="M2.8 3v3.4h3.4" />
    <path d="M3.1 6.400A5.3 5.3 0 1 1 2.7 8.9" />
  </Icon>
);

export const TuningForkIcon = () => (
  <Icon>
    <path d="M5.5 1.800v4a2.5 2.5 0 0 0 5 0v-4M8 8.300v5.9" />
  </Icon>
);

// One wave across a screen.
export const ScopeIcon = () => (
  <Icon>
    <rect x="1.600" y="2.800" width="12.800" height="10.400" rx="1.600" />
    <path d="M4 8c1-3.600 2.400-3.600 4 0s3 3.600 4 0" />
  </Icon>
);

export const MetronomeIcon = () => (
  <Icon>
    <path d="M5.6 2.500h4.800l2.3 11H3.300z" />
    <path d="M8 10.5 11.8 4M4 10.500h8" />
  </Icon>
);

// A finger's tap: rings around a point.
export const TempoIcon = () => (
  <Icon>
    <circle cx="8" cy="8" r="1.4" fill="currentColor" />
    <path d="M4.900 11.100a4.4 4.4 0 0 1 0-6.200M11.100 4.900a4.4 4.4 0 0 1 0 6.200" />
  </Icon>
);

// Clips on three tracks.
export const TracksIcon = () => (
  <Icon>
    <path d="M2.500 4h7M5.500 8h8M3.500 12h6.500" strokeWidth="2.600" />
  </Icon>
);

export const ImportIcon = () => (
  <Icon>
    <path d="M8 2v7.500M5 6.8 8 9.800l3-3" />
    <path d="M2.5 10.500v2c0 .6.5 1 1 1h9c.600 0 1-.4 1-1v-2" />
  </Icon>
);

export const ExportIcon = () => (
  <Icon>
    <path d="M8 9.800V2.300M5 5.200l3-3 3 3" />
    <path d="M2.5 10.500v2c0 .6.5 1 1 1h9c.600 0 1-.4 1-1v-2" />
  </Icon>
);

export const TrashIcon = () => (
  <Icon>
    <path d="M2.8 4.300h10.400M6.3 4.300V2.800h3.400v1.500M4.2 4.300l.6 8.400c0 .5.5.9 1 .9h4.400c.500 0 1-.4 1-.9l.6-8.400M6.7 7v4M9.3 7v4" />
  </Icon>
);

export const PencilIcon = () => (
  <Icon>
    <path d="m2.5 13.5.7-3.2 7.6-7.600a1.5 1.5 0 0 1 2.5 2.500l-7.6 7.600z" />
    <path d="m9.7 3.8 2.5 2.5" />
  </Icon>
);

export const PlusIcon = () => (
  <Icon>
    <path d="M8 3v10M3 8h10" />
  </Icon>
);

// An amp head: the rig.
export const AmpIcon = () => (
  <Icon>
    <rect x="1.8" y="3.5" width="12.4" height="9" rx="1.5" />
    <path d="M1.8 9h12.4" />
    <path d="M4.5 11h.01M7 11h.01M9.5 11h.01" strokeWidth="1.8" />
  </Icon>
);

export const LoopIcon = () => (
  <Icon>
    <path d="M11.5 2.5 13.5 4.500l-2 2" />
    <path d="M13.2 4.500H5.500a3 3 0 0 0-3 3v.5M4.5 13.500l-2-2 2-2" />
    <path d="M2.8 11.500h7.700a3 3 0 0 0 3-3V8" />
  </Icon>
);

export const RecordIcon = () => (
  <Icon>
    <circle cx="8" cy="8" r="5.7" />
    <circle cx="8" cy="8" r="2.3" fill="currentColor" stroke="none" />
  </Icon>
);

// A stage light: Live Mode.
export const LiveIcon = () => (
  <Icon>
    <path d="M9 1.8 3.5 9h4l-.8 5.200L12.5 7h-4z" />
  </Icon>
);

export const PedalIcon = () => (
  <Icon>
    <rect x="3.5" y="1.8" width="9" height="12.4" rx="1.8" />
    <circle cx="8" cy="10.7" r="1.5" />
    <path d="M6 4.800h.01M10 4.800h.01" strokeWidth="2" />
  </Icon>
);

export const SpeakerIcon = () => (
  <Icon>
    <rect x="2" y="2" width="12" height="12" rx="1.8" />
    <circle cx="8" cy="8" r="3.6" />
    <circle cx="8" cy="8" r="0.9" fill="currentColor" stroke="none" />
  </Icon>
);

export const RackIcon = () => (
  <Icon>
    <rect x="1.5" y="2.8" width="13" height="4.4" rx="1" />
    <rect x="1.5" y="8.8" width="13" height="4.4" rx="1" />
    <path d="M4 5h.01M4 11h.01M7 5h5M7 11h5" />
  </Icon>
);

// Back round to what was just played, and hold on to it.
export const KeepIcon = () => (
  <Icon>
    <path d="M3 8a5 5 0 1 0 1.600-3.700M2.600 2.400l1.700 2.200 2.500-.9" />
    <circle cx="8" cy="8" r="1.700" fill="currentColor" stroke="none" />
  </Icon>
);

// One wave laid over another.
export const MatchIcon = () => (
  <Icon>
    <path d="M1.500 8c1.600-5.300 3.200-5.300 4.800 0s3.200 5.300 4.800 0 2.400-4 3.400-2.500" />
    <path d="M1.500 10.500c1.600-5.300 3.200-5.300 4.800 0s3.200 5.300 4.800 0 2.400-4 3.400-2.500" opacity="0.5" />
  </Icon>
);

export const SlidersIcon = GearIcon;

// Radio waves from a point: learn from the controller.
export const LearnIcon = () => (
  <Icon>
    <circle cx="8" cy="8" r="1.3" fill="currentColor" stroke="none" />
    <path d="M5.2 5.200a4 4 0 0 0 0 5.600M10.8 5.200a4 4 0 0 1 0 5.600M3.2 3.200a6.8 6.8 0 0 0 0 9.600M12.8 3.200a6.8 6.8 0 0 1 0 9.6" />
  </Icon>
);

export const VolumeIcon = () => (
  <Icon>
    <path d="M2.5 6.300h2.300L8 3.500v9L4.8 9.700H2.500z" />
    <path d="M10.5 5.800a3.2 3.2 0 0 1 0 4.400M12.3 4a5.7 5.7 0 0 1 0 8" />
  </Icon>
);

export const ControllerIcon = () => (
  <Icon>
    <rect x="1.5" y="4" width="13" height="8" rx="1.5" />
    <path d="M4.3 9.500h.01M8 9.500h.01M11.7 9.500h.01" strokeWidth="2.2" />
    <path d="M4 6.500h8" />
  </Icon>
);
