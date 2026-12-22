// What the report on a translated preset looks like.
import type { Session } from '../types';

export const sampleImportReport: Session['imported'] = {
  name: 'My Old Rack',
  lines: [
    {
      kind: 'substituted',
      source: 'Skreamer',
      text: "became OpenRig's Overdrive; carried over: Drive, Tone, Level",
      target: 'Overdrive',
      carried: ['Drive', 'Tone', 'Level'],
    },
    {
      kind: 'substituted',
      source: 'Noise Gate',
      text: "became OpenRig's Noise Gate; carried over: Threshold -33.0 dB; not carried: its release of 15924 ms (longer than this one goes)",
      target: 'Noise Gate',
      carried: ['Threshold -33.0 dB'],
      missed: ['its release of 15924 ms (longer than this one goes)'],
    },
    {
      kind: 'substituted',
      source: 'Ultrasonic',
      text: "Path A: became OpenRig's Ironclad, its nearest kind of amp; carried over: Gain, Bass, Middle, Treble, Presence, Master",
      target: 'Ironclad',
      where: 'Path A',
      detail: 'the nearest kind of amp',
      carried: ['Gain', 'Bass', 'Middle', 'Treble', 'Presence', 'Master'],
    },
    {
      kind: 'carried',
      source: 'Reflektor',
      text: 'Path A: its own impulse response is loaded in the IR Loader, saved as Studio 412.wav',
      target: 'IR Loader',
      where: 'Path A',
      detail: 'its own impulse response, saved as Studio 412.wav',
    },
    {
      kind: 'substituted',
      source: 'EQ Graphic',
      text: "Path B: became OpenRig's Graphic EQ 10, at OpenRig's default settings (off, as in the file)",
      target: 'Graphic EQ 10',
      where: 'Path B',
      off: true,
    },
    {
      kind: 'substituted',
      source: 'PsycheDelay',
      text: "Path B: became OpenRig's Stereo Delay; carried over: Feedback, Cross, Mix",
      target: 'Stereo Delay',
      where: 'Path B',
      carried: ['Feedback', 'Cross', 'Mix'],
    },
    { kind: 'skipped', source: 'Grain Delay', text: "OpenRig doesn't know this component yet", detail: "OpenRig doesn't know this component yet" },
    { kind: 'carried', source: 'Tempo', text: '110.00 BPM, as in the file', target: 'Tempo', detail: '110.00 BPM' },
    {
      kind: 'note',
      source: '',
      text: "Knobs are carried over by position. Most times, frequencies and thresholds are left at OpenRig's defaults: the file doesn't say what they are.",
    },
    {
      kind: 'note',
      source: '',
      text: "This is the same kind of rig in the same order, built from OpenRig's own gear. It won't sound the same as the original: adjust it by ear.",
    },
  ],
};
