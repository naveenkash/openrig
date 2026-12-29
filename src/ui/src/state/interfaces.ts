// Instrument inputs whose makers publish what they take at full scale with the gain at its lowest
// (SOURCES.md, Levels, has where each figure is from).
export interface KnownInterface {
  name: string;
  dbu: number;
}

export const INTERFACES: KnownInterface[] = [
  { name: 'Arturia MiniFuse 2', dbu: 11.5 },
  { name: 'Audient EVO 4', dbu: 10 },
  { name: 'Audient iD4 MkII', dbu: 12 },
  { name: 'Behringer UMC22', dbu: 2 },
  { name: 'Focusrite Clarett+ 2Pre', dbu: 15 },
  { name: 'Focusrite Scarlett 2i2 (2nd gen)', dbu: 13 },
  { name: 'Focusrite Scarlett 2i2 (3rd gen)', dbu: 12.5 },
  { name: 'Focusrite Scarlett 2i2 (4th gen)', dbu: 12 },
  { name: 'Focusrite Scarlett 4i4 (4th gen)', dbu: 12 },
  { name: 'Focusrite Scarlett Solo (3rd gen)', dbu: 12.5 },
  { name: 'Focusrite Scarlett Solo (4th gen)', dbu: 12 },
  { name: 'IK Multimedia AXE I/O', dbu: 14 },
  { name: 'IK Multimedia iRig HD X', dbu: 9 },
  { name: 'MOTU M2', dbu: 16 },
  { name: 'MOTU M4', dbu: 16 },
  { name: 'Solid State Logic SSL 2', dbu: 15 },
  { name: 'Solid State Logic SSL 2+', dbu: 15 },
  { name: 'Steinberg UR22C', dbu: 11.2 },
  { name: 'Steinberg UR22mkII', dbu: 10.7 },
  { name: 'Tascam US-2x2HR', dbu: 12.2 },
  { name: 'Universal Audio Apollo Solo', dbu: 12.5 },
  { name: 'Universal Audio Apollo Twin X', dbu: 12.2 },
  { name: 'Universal Audio Volt 1', dbu: 12.5 },
  { name: 'Universal Audio Volt 2', dbu: 12.5 },
  { name: 'Universal Audio Volt 276', dbu: 12.5 },
  { name: 'Zoom UAC-232', dbu: 11.5 },
];
