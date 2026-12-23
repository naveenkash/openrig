# The interface

- Folders go one way: `ui`, `bridge` < `state` < `components` < `gear` < `views`. `scripts/check-structure.mjs` enforces this.
- **Style with Tailwind classes** in the markup, on the colours and fonts in `tailwind.css` (1 unit is 1 px). A string used in more than one place goes in `ui/classes.ts`. `styles.css` is only for hardware. Leave a space before `${` in a class string, or Tailwind misses the class.
- State is a plain class (`is-on`) with a variant (`[&.is-on]:`). Precedence is `[&&]:`, not `!`.
- The engine owns the rules. The interface never works out for itself what fits a slot, how a rig is routed or what a parameter's range is: it reads them from the catalog, the snapshot or `bridge/generated/`.
- Gear is drawn by `tools/gearart` (Blender), not in CSS. Changed a look or a faceplate's layout? Measure and render that unit again (ARCHITECTURE.md, Tools).
- Values that change every frame (meters, drags, the tuner) go through a ref or `state/meters.ts`, not React state.
- No `any`, no `@ts-ignore`. Logic worth testing goes in a plain `.ts` file with a `.test.ts` beside it.
- Every control has a `title` or `aria-label`: it is the tooltip, and what the self-test looks for.
- Look in `components/` before making a new button, menu, dialog, knob or fader.

## Mistakes made here, and the rule each one left

- **A number was shown that wasn't measured.** The mic and room meters were the cab's output split by the faders. The user asked for no estimates.
  *Rule:* if the UI shows a level, latency or time, measure it or read it from the source. If that costs CPU, pay it only while someone is looking. Never present a derived figure as a reading (this is why the audio page shows the driver's own latencies and no "round trip" total).
- **Two drawn parts rotated about different points.** The mic stand and the mic body each had their own `transform-origin`, so they came apart; the overhead drop ended in mid-air.
  *Rule:* things that are one object are one element (or one SVG group) with one transform. Look at the screenshot at 1.5x or more before calling UI work done; a thumbnail hides gaps.
