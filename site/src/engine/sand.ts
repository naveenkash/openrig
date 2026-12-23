// Loose sand drifting over every wall, behind everything. The graphics card
// moves the grains; they ride along with the walls and part round the pointer.
import { live, type Mode, type Wall } from './live';

/** What the sand lies on: how far along the walls the screen is, the colour of each wall, and the pointer. */
interface Ground {
  along: number;
  wallAt(i: number): Wall;
  hand: { x: number; y: number; tx: number; ty: number };
}

// Two colours of sand for each wall.
const SAND: Record<Mode, Record<Wall, number[][]>> = {
  light: {
    red: [
      [255, 243, 220],
      [250, 187, 41],
    ],
    yellow: [
      [255, 247, 226],
      [150, 78, 4],
    ],
    blue: [
      [255, 243, 220],
      [143, 208, 196],
    ],
    violet: [
      [255, 243, 220],
      [186, 160, 246],
    ],
    mint: [
      [250, 255, 250],
      [28, 104, 98],
    ],
    silver: [
      [255, 255, 255],
      [112, 124, 119],
    ],
    ink: [
      [250, 187, 41],
      [255, 243, 220],
    ],
  },
  dark: {
    red: [
      [255, 214, 190],
      [240, 84, 58],
    ],
    yellow: [
      [255, 243, 220],
      [246, 185, 31],
    ],
    blue: [
      [255, 243, 220],
      [104, 152, 240],
    ],
    violet: [
      [255, 243, 220],
      [160, 128, 240],
    ],
    mint: [
      [255, 243, 220],
      [143, 208, 196],
    ],
    silver: [
      [255, 243, 220],
      [150, 164, 160],
    ],
    ink: [
      [250, 187, 41],
      [255, 243, 220],
    ],
  },
};
const MOVE_GRAINS = `#version 300 es
precision highp float;
in vec2 grain; in vec4 seed; out vec2 next;
uniform float dt, time, slide; uniform vec2 plate; uniform vec3 finger;
vec2 wind(vec2 p) { return vec2(sin(p.y * 4.1 + time * 0.21) + 0.6 * sin(p.y * 7.3 - p.x * 2.0 - time * 0.17), cos(p.x * 3.7 - time * 0.19) + 0.6 * cos(p.x * 6.1 + p.y * 2.6 + time * 0.23)); }
float chance(vec2 p) { vec3 q = fract(vec3(p.xyx) * 0.1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }
void main() {
  vec2 p = mod(grain - vec2(slide, 0.0) + 0.03, plate + 0.06) - 0.03;
  p += (wind(p) * 0.016 + vec2(0.012, 0.0)) * (0.5 + seed.w) * dt;
  vec2 away = p - finger.xy;
  p += (away + 0.6 * vec2(-away.y, away.x)) / (length(away) + 0.01) * exp(-dot(away, away) / 0.009) * 0.5 * finger.z * dt;
  // A few start again somewhere else, so no spot runs dry and none pile up at an edge.
  if (chance(seed.zw * 733.0 + mod(time, 97.0)) < dt * 0.04 || any(greaterThan(abs(p - plate * 0.5), plate * 0.5 + 0.03)))
    p = vec2(chance(seed.xy * 917.0 + mod(time, 91.0)), chance(seed.yx * 613.0 - mod(time, 83.0))) * plate;
  next = p;
}`;
const DRAW_GRAINS = `#version 300 es
precision highp float;
in vec2 grain; in vec4 seed; out vec4 tint;
uniform float dpr, share, along; uniform vec2 plate; uniform vec3 tints[8];
void main() {
  vec2 at = grain / plate;
  gl_Position = seed.w > share ? vec4(2.0, 2.0, 2.0, 1.0) : vec4(at.x * 2.0 - 1.0, 1.0 - at.y * 2.0, 0.0, 1.0);
  gl_PointSize = dpr * (1.0 + 1.1 * seed.w * seed.w * seed.w);
  // Where two walls run into each other, so does their sand.
  float wall = floor(fract(along) + at.x + (seed.x + seed.y - 1.0) * 0.26) + 1.0;
  vec3 c = tints[int(clamp(wall, 0.0, 3.0)) * 2 + (seed.z > 0.7 ? 1 : 0)];
  float a = 0.65;
  tint = vec4(c * a, a);
}`;
const PAINT = `#version 300 es
precision mediump float;
in vec4 tint; out vec4 colour;
void main() { float d = length(gl_PointCoord - 0.5); colour = tint * (1.0 - smoothstep(0.32, 0.5, d)); }`;

export function makeSand(sand: HTMLCanvasElement, stage: Ground) {
  const context = sand.getContext('webgl2', { antialias: false, powerPreference: 'low-power' });
  if (!context) return null; // no graphics card to ask: plain walls are fine
  const gl = context;
  const build = (vs: string, fs: string, out?: string) => {
    const prog = gl.createProgram();
    (
      [
        [gl.VERTEX_SHADER, vs],
        [gl.FRAGMENT_SHADER, fs],
      ] as [number, string][]
    ).forEach(([type, src]) => {
      const s = gl.createShader(type)!;
      gl.shaderSource(s, src);
      gl.compileShader(s);
      gl.attachShader(prog, s);
    });
    ['grain', 'seed'].forEach((name, i) => gl.bindAttribLocation(prog, i, name));
    if (out) gl.transformFeedbackVaryings(prog, [out], gl.INTERLEAVED_ATTRIBS);
    gl.linkProgram(prog);
    if (!gl.getProgramParameter(prog, gl.LINK_STATUS)) return null;
    return {
      prog,
      at: new Proxy({} as Record<string, WebGLUniformLocation | null>, { get: (o, k: string) => (k in o ? o[k] : (o[k] = gl.getUniformLocation(prog, k))) }),
    };
  };
  const mover = build(MOVE_GRAINS, '#version 300 es\nprecision lowp float; out vec4 o; void main() { o = vec4(0.0); }', 'next'),
    painter = build(DRAW_GRAINS, PAINT);
  if (!mover || !painter) return null;
  const count = innerWidth < 700 ? 14000 : 46000,
    seeds = Float32Array.from({ length: count * 4 }, Math.random);
  const grains = Float32Array.from({ length: count * 2 }, (_, i) => Math.random() * (i % 2 ? 1 : innerWidth / innerHeight));
  const buffer = (data: Float32Array<ArrayBuffer>, use: number) => {
    const b = gl.createBuffer();
    gl.bindBuffer(gl.ARRAY_BUFFER, b);
    gl.bufferData(gl.ARRAY_BUFFER, data, use);
    return b;
  };
  const feed = (slot: number, b: WebGLBuffer, size: number) => {
    gl.bindBuffer(gl.ARRAY_BUFFER, b);
    gl.enableVertexAttribArray(slot);
    gl.vertexAttribPointer(slot, size, gl.FLOAT, false, 0, 0);
  };
  const fixed = buffer(seeds, gl.STATIC_DRAW),
    two = [buffer(grains, gl.DYNAMIC_COPY), buffer(grains, gl.DYNAMIC_COPY)];
  const read = two.map((b) => {
    const a = gl.createVertexArray();
    gl.bindVertexArray(a);
    feed(0, b, 2);
    feed(1, fixed, 4);
    return a;
  });
  gl.bindVertexArray(null);
  gl.bindBuffer(gl.ARRAY_BUFFER, null);
  const write = gl.createTransformFeedback();
  gl.enable(gl.BLEND);
  gl.blendFunc(gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
  const { prog: moveProg, at: moveAt } = mover,
    { prog: drawProg, at: drawAt } = painter;
  const plate = { share: 1, side: 0, time: 0, was: stage.along, tints: [] as number[][], w: 0, h: 0, slow: 0, press: 0 };
  function setPlate() {
    const dpr = Math.min(2, devicePixelRatio || 1);
    plate.w = sand.clientWidth;
    plate.h = sand.clientHeight;
    sand.width = Math.round(plate.w * dpr);
    sand.height = Math.round(plate.h * dpr);
  }
  function shake(dt: number) {
    // move every grain on by dt seconds
    const prog = moveProg,
      at = moveAt,
      a = plate.side,
      b = 1 - a;
    plate.time += dt;
    gl.useProgram(prog);
    gl.uniform2f(at.plate, plate.w / plate.h, 1);
    gl.uniform1f(at.time, plate.time);
    gl.uniform1f(at.dt, dt);
    gl.uniform1f(at.slide, ((stage.along - plate.was) * plate.w) / plate.h);
    gl.uniform3f(at.finger, stage.hand.x / plate.h, stage.hand.y / plate.h, plate.press);
    plate.was = stage.along;
    gl.bindVertexArray(read[a]);
    gl.bindTransformFeedback(gl.TRANSFORM_FEEDBACK, write);
    gl.bindBufferBase(gl.TRANSFORM_FEEDBACK_BUFFER, 0, two[b]);
    gl.enable(gl.RASTERIZER_DISCARD);
    gl.beginTransformFeedback(gl.POINTS);
    gl.drawArrays(gl.POINTS, 0, count);
    gl.endTransformFeedback();
    gl.disable(gl.RASTERIZER_DISCARD);
    gl.bindTransformFeedback(gl.TRANSFORM_FEEDBACK, null);
    plate.side = b;
  }
  function show(atOnce = false) {
    const prog = drawProg,
      at = drawAt,
      { along } = stage,
      first = Math.floor(along) - 1, // the walls on screen, and the ones beside them
      tints: number[] = [];
    gl.viewport(0, 0, sand.width, sand.height);
    gl.clearColor(0, 0, 0, 0);
    gl.clear(gl.COLOR_BUFFER_BIT);
    gl.useProgram(prog);
    gl.uniform2f(at.plate, plate.w / plate.h, 1);
    gl.uniform1f(at.along, along);
    gl.uniform1f(at.share, plate.share);
    gl.uniform1f(at.dpr, sand.width / plate.w);
    for (let n = 0; n < 4; n++) {
      const i = first + n,
        goal = SAND[live.mode][stage.wallAt(i)].flat(),
        now = (plate.tints[i] ??= goal.slice());
      now.forEach((v, c) => {
        now[c] += (goal[c] - v) * (atOnce ? 1 : 0.08);
      });
      tints.push(...now.map((v) => v / 255));
    }
    gl.uniform3fv(at.tints, tints);
    gl.bindVertexArray(read[plate.side]);
    gl.drawArrays(gl.POINTS, 0, count);
  }
  function drift(dt: number) {
    if (!plate.w) return;
    if (sand.clientWidth !== plate.w || sand.clientHeight !== plate.h) setPlate();
    const moving = Math.hypot(stage.hand.tx - stage.hand.x, stage.hand.ty - stage.hand.y) > 2; // a hand at rest lets the sand close up again
    plate.press += ((moving ? 1 : 0) - plate.press) * (1 - Math.exp(-dt / (moving ? 160 : 900)));
    shake(Math.min(dt, 34) / 1000);
    show();
    // A machine that can't keep up shows fewer grains instead of stuttering.
    plate.slow = plate.slow * 0.95 + (dt > 25 ? 0.05 : 0);
    if (plate.slow > 0.6 && plate.share > 0.3) {
      plate.share *= 0.75;
      plate.slow = 0;
    }
  }
  return { setPlate, show, drift };
}
