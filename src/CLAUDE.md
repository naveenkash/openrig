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
