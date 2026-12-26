// Song tone match: a pretend one, with a result to look at. The rig changes
// too, so undoing it can be tried.
import { commands, emit } from './host';
import { capture, changed, restore, rigDoc } from './rig';
import { record } from './session';

let timer = 0;
const file = 'solo-guitar.wav';
const wave = (a: number, b: number) => Array.from({ length: 21 }, (_, i) => 14 - Math.abs(i - 8) * 1.7 - (i > 15 ? (i - 15) * 4 : 0) + a * Math.sin(i * b));

commands.toneMatchOpen = () => ({ ok: true, playedSeconds: 12.4 });

commands.toneMatchStart = (a) => {
  window.clearInterval(timer);
  let progress = 0;
  timer = window.setInterval(() => {
    progress += 0.04;
    if (progress < 1) return emit('toneMatch', { state: 'working', file, progress });
    window.clearInterval(timer);
    if (window.location.search.includes('matchFails'))
      return emit('toneMatch', { state: 'failed', file, error: "There's too little guitar in this recording: use at least two seconds of it" });
    const part = a.samePart === true;
    record(capture(), '', 'Tone Match');
    const now = rigDoc();
    restore({ ...now, zones: { ...now.zones, 'b0.amp': [{ type: 'amp.ironclad', bypass: false, params: { gain: 7 } }] } });
    changed();
    emit('toneMatch', {
      state: 'done',
      file,
      amp: 'Ironclad',
      gain: 7,
      cab: 'Modern 4x12',
      eq: part,
      difference: part ? 1.4 : 3.1,
      recording: wave(2, 0.9),
      rig: wave(part ? 1 : -2, 0.8),
    });
  }, 80);
  return { ok: true };
};

commands.toneMatchCancel = () => {
  window.clearInterval(timer);
  return { ok: true };
};
