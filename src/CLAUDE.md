# The C++: `dsp`, `engine`, `gear`, `presets`, `recorder`, `app`, `plugin`

- Layers go one way: `dsp` < `engine` < `gear` < `presets` < `recorder` < `app` < `plugin`. A lower layer that needs something from a higher one asks through an interface it declares itself (`recorder/Host.h`). `scripts/check-structure.mjs` enforces this.
- **Audio thread** (`processBlock`, `Block::process`, everything they call): no allocation, locks, file access, logging or exceptions. Build on another thread, hand over a pointer, free through the `RetireBin`. New audio code gets a test under `test::AllocationGuard`.
- `OpenRigProcessor` is a host adapter. What the app does belongs in `app/`, in the part it is about (`RigSession`, `MidiControl`, `LiveControl`, `HostParameters`, `LooperControl`); `AppCore` only ties them together.
- A new UI command goes in the `app/commands/` file for its area. Arguments come from outside: check them, and answer with `fail("...")` in words a player understands.
- Look in `dsp/` (`Smooth.h`, `Util.h`, `Biquad.h`, `DelayLine.h`) before writing a filter, ramp or decibel conversion.
- New gear: its block, an entry in `gear/GearCatalog.cpp`, a look in `src/ui/src/gear/looks.ts` and its picture (`tools/gearart`), tests, then regenerate the catalog.
- Comments say why, or what a reader can't see. They don't retell the code.

## Mistakes made here, and the rule each one left

- **Bypass ignored latency.** A bypassed block returned its input untouched while the paths beside it were still padded for its latency, so it sat early.
  *Rule:* anything that reports latency must have that latency in every state: on, off and mid-fade. Test parallel paths with an impulse and check that it lands on the same sample in each state.
- **State was sized once from a value that changes later.** The bypass delay line was allocated from `latencySamples()` at compile time; a capture reports its latency only after it loads. `Schedule::stale()` only looked at grouped paths.
  *Rule:* when caching something derived from a block's `latencySamples()`, sample rate or loaded file, add it to the staleness check in the same change, and test "value changes after compile".
- **A paused processor restarted with old contents.** The meter convolvers, when idle, still held the previous impulse response and history; the capture amp's dry delay line did the same when Mix came back off 100%.
  *Rule:* anything that stops being fed (a gated tap, a delay line used only in some modes) must be reset when it starts again, and must not report until it has caught up.
- **A default was fixed in one place and came back by another route.** First run was changed to open one input (two inputs halve a guitar into a mono rig), but switching driver reopened JUCE's two-input default.
  *Rule:* when overriding a library default, find every call that can reapply it (here: first run, device change, driver change) and route them all through one function.
- **Stretching is linear; re-levelling is not.** `IrCabBlock::stretch` renormalises level, so parts of an impulse response stretched one by one don't sum to the stretched whole.
  *Rule:* to process parts that must still sum to a whole, split linear steps from gain steps and apply the whole's gain to every part.
- **Work was repeated on every step of a drag.** The meter setup mixed a three-second impulse response on each mic move even when the result wasn't used.
  *Rule:* anything on the path of a knob or drag (25 rebuilds a second) computes only what the current settings need. Check the early-outs before the expensive call, not after.
- **A take was frozen before its rig was ready, and with the last take's echoes in it.** The freezer waited for the schedule but not for the cab's response, and reused the rig without clearing it.
  *Rule:* offline work waits for `RigSession::areBlocksSettled()` (a block that's off never settles, so don't ask it) and calls `reset()` before each job.
- **Six amps showed a Bright switch that did nothing.** Every amp got the same controls, whatever its model could do.
  *Rule:* a control exists only where it changes the sound; test each one for an audible difference.
- **A part on the drawing was missing from the amp.** Tarpit had no 270 pF across its inverter's plates and read 1.4 dB dull at Presence 10; its bias was first taken from a note (−55 V on standby) instead of the chart's reading at the pins (−53 V).
  *Rule:* before modelling an amp, list every part and every printed voltage on the drawing, both columns of the maker's chart if it has two, and tick each off against the model. A reading at the tube's pin beats a note about how to set it.
- **Only one of an amp's two drawings was read.** Bramble's volumes were made linear from the reissue's drawing because the 5F6-A schematic prints no tapers; Fender's layout for the same amp marks them 1M AUD. The amp broke up 15 dB of input too early at Volume 4.
  *Rule:* read the layout as well as the schematic: pot tapers, lead dress and part ratings are often only on one. A reissue's drawing stands in only for what neither original drawing gives.
- **Parts were ticked off against the reference script, not against the amp.** Three amps lacked the 47 pF their drawings print between the inverter's plates, Foxglove had a later amp's tone parts (470 pF, 220k, 22k for 500 pF, 250k, 25k) and Tarpit's second tone capacitor went to the wrong end of its Mid pot, 3 dB short of bass with Bass at 0. The scripts had most of them right, and the amps passed inside the margin.
  *Rule:* a part read from a drawing is asserted on the model itself (`tests/test_amp_drawing.cpp`), and where a wire lands on a pot (end or wiper) is read as carefully as a value. When a reference row is regenerated, the run that made it is kept beside the script.
- **A redrawn schematic was taken for the maker's.** Amberline's first volume had 500 pF across it from a third party's redrawing and the 2001 reissue; Marshall's own sheet for the 1960s amp prints 100 pF. The amp was 6 to 9 dB short of low mids against a real head and broke up 5.9 dB early against a 1964 amp.
  *Rule:* the maker's own sheet for the year being modelled outranks a redrawing, a reissue and a later issue. Where they disagree, a capture of a real amp of that year decides, and `SOURCES.md` names which sheet each part is from.
- **A signal's figure was used for a steady thing.** The inverter's grid leak looks like 1.86M to a signal because the tail it returns to follows the grid, and the capacitor's charge was drained through that. The charge is steady, and steadily both grids ride the tail, so it drains through the 1M on the drawing. A hard-driven note fell 6.7 dB where the drawing solved in time falls 3.0.
  *Rule:* a resistance or gain worked out for small signals is not reused for bias shift, charge or anything else slow without asking what the rest of the circuit does at that speed. An overdriven stage is checked against the drawing solved in time, not only against the small-signal solve.
- **A part was put on the wrong side of another, in nine amps and in the scripts that check them.** The 1M at the input sockets is across socket 1, before the two 68k; it was modelled after them, as a divider that left 0.967 of the lead on the grid. Amp and reference agreed because both were written from the same reading, not from the drawing.
  *Rule:* where two parts meet, read from the drawing which node each end lands on, and write the netlist from the crop, not from the amp's code or from memory of how such circuits usually go. A reference script is read against the drawing as carefully as the amp is.
- **A number with no source sat in three amps.** The resistance feeding the inverter's grid was 70k on Bramble, Amberline and Foxglove; the tone controls solve to 111k to 128k, and the low figure made a hard-driven note fall 10 dB where a real amp's falls 1.5.
  *Rule:* every constant in an amp has a line in `SOURCES.md` saying where it comes from, written in the same change. One that can't be given a source is solved from the drawing or marked as an assumption there.
- **A tube was fitted to one maker's sheet, and only in one mode.** The 6550 came from Tung-Sol's pentode charts alone; its screen drew a quarter less than both Tung-Sol's and GE's ultra-linear tables print, and Sunn's own screen voltages showed it. The KT66 and EL34 had the same gap: both drew nothing at the screen at rest.
  *Rule:* gather every maker's sheet for a tube before fitting it, and check plate and screen current at a printed point in the mode the amp uses (pentode, ultra-linear, triode). `tests/test_amp_sources.cpp` fails for a power tube with no such point.
- **Something small was modelled before it was measured, and something missing was chased as if paper could settle it.** The lower supplies' sag is worth 0.06 dB; the output transformer's copper and the breakup point are in no published source.
  *Rule:* solve the whole circuit with and without a detail first, and model it only if a player could hear it. On the first day, write in `SOURCES.md` what no drawing or sheet gives, and stop looking for it there.
- **New power-stage work slowed every amp.** The transformer taps were added to the shared solve and cost 0.6% of a core on amps without taps.
  *Rule:* a feature one amp needs sits behind a compile-time or once-per-block branch, and the benchmark is run alone before and after.
