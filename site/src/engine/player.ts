// The dry and wet clips run together and only the balance between them changes,
// so switching keeps your place in the music.
import { live } from './live';
import { clamp } from './math';

export const LENGTH = 18;
export type Side = 'dry' | 'rig';
const SIDES: Side[] = ['dry', 'rig'];

export class Player {
  track = 'amber-crunch';
  side: Side = 'rig';
  wanted = false; // the visitor pressed play, even if the clip is still loading
  /** Called when play starts or stops; failed is true when a clip didn't load. */
  onState: (on: boolean, failed: boolean) => void = () => {};
  /** Called every frame while there is something to show. */
  onFrame: () => void = () => {};

  private ctx?: AudioContext;
  private gains?: GainNode[];
  private meter?: AnalyserNode;
  private meterData = new Float32Array(1024);
  private buffers = new Map<string, Promise<AudioBuffer[]>>();
  private sources: AudioBufferSourceNode[] = [];
  private startedAt = 0;
  private offset = 0;
  private request = 0;

  get position() {
    return live.playing ? clamp(this.offset + this.ctx!.currentTime - this.startedAt, 0, LENGTH) : this.offset;
  }

  async play() {
    const mine = ++this.request;
    this.set(true);
    try {
      const ctx = (this.ctx ??= new AudioContext());
      if (ctx.state !== 'running') await ctx.resume();
      this.gains ??= this.wire(ctx);
      const both = await this.load(ctx, this.track);
      if (mine !== this.request) return; // paused, or another track picked meanwhile
      this.halt();
      if (this.offset >= LENGTH - 0.05) this.offset = 0;
      this.startedAt = ctx.currentTime + 0.02;
      this.sources = both.map((buffer, i) => {
        const src = ctx.createBufferSource();
        src.buffer = buffer;
        src.connect(this.gains![i]);
        src.start(this.startedAt, this.offset);
        return src;
      });
      live.playing = true;
      this.sources[1].onended = () => {
        this.halt();
        this.offset = 0;
        this.set(false);
      };
      requestAnimationFrame(this.tick);
    } catch {
      if (mine === this.request) this.set(false, true);
    }
  }
  pause() {
    const at = this.position;
    this.request++;
    this.halt();
    this.offset = at;
    this.set(false);
  }
  seek(to: number) {
    this.request++;
    this.halt();
    this.offset = to;
    if (this.wanted) this.play();
  }
  pick(track: string) {
    this.track = track;
    this.seek(0);
  }
  turn(side: Side) {
    this.side = side;
    this.gains?.forEach((g, i) => g.gain.setTargetAtTime(SIDES[i] === side ? 1 : 0, this.ctx!.currentTime, 0.012));
  }

  private set(on: boolean, failed = false) {
    this.wanted = on;
    this.onState(on, failed);
  }
  private halt() {
    this.sources.forEach((s) => {
      s.onended = null;
      s.stop();
    });
    this.sources = [];
    live.playing = false;
  }
  private wire(ctx: AudioContext) {
    const gains = SIDES.map((s) => {
      const g = ctx.createGain();
      g.gain.value = s === this.side ? 1 : 0;
      g.connect(ctx.destination);
      return g;
    });
    this.meter = ctx.createAnalyser();
    this.meter.fftSize = 1024;
    gains[1].connect(this.meter); // the cab moves with what comes out of the rig
    return gains;
  }
  private load(ctx: AudioContext, name: string) {
    let both = this.buffers.get(name);
    if (!both) {
      both = Promise.all(
        SIDES.map(async (s) => {
          const res = await fetch(`audio/${name}-${s}.mp3`);
          if (!res.ok) throw new Error(`${res.status}`);
          return ctx.decodeAudioData(await res.arrayBuffer());
        }),
      );
      both.catch(() => this.buffers.delete(name));
      this.buffers.set(name, both);
    }
    return both;
  }
  private tick = () => {
    let level = 0;
    if (live.playing) {
      this.meter!.getFloatTimeDomainData(this.meterData);
      for (const v of this.meterData) level += v * v;
      level = Math.sqrt(level / this.meterData.length);
    }
    live.push += (level - live.push) * (level > live.push ? 0.6 : 0.18);
    this.onFrame();
    if (live.playing || live.push > 0.002) requestAnimationFrame(this.tick);
  };
}
