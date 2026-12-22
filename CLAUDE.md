# OpenRig: notes for working in this repo

Read `ARCHITECTURE.md` for how the code fits together. This file is the short list of rules and of mistakes already made here, so they aren't made twice.

## Commands

- UI first, then C++ (the UI is baked into the binary):
  `cd src/ui && npx tsc --noEmit -p . && npx vitest run && npx vite build`, then `cmake --build build`.
- Landing page (separate from the plugin): `cd src/site && npm test && npm run build`; `npm run dev` serves it on port 5188.
- Tests: `ctest --test-dir build -j8`, or one tag: `./build/tests/openrig_tests "[cab]"`.
- After changing any gear's parameters: `OPENRIG_UPDATE_CATALOG=1 ./build/tests/openrig_tests "The UI's mock gear catalog matches the engine"`.
- Sanitizer: `cmake --build build-asan --target openrig_tests && ASAN_OPTIONS=detect_leaks=0 ./build-asan/tests/openrig_tests`.
- Benchmark (run alone, nothing else building): `cmake --build build-release --target openrig_bench && ./build-release/bench/openrig_bench`.
- App window and plugin formats: `scripts/ui-selftest.sh build Debug`, `scripts/validate.sh build Debug`.
- Release app: `cmake --build build-release --target OpenRig_Standalone`.
- C++ builds with `-Werror -Wshadow`. Format TypeScript with `npx prettier --single-quote --print-width 160 --write <files>`.

## Rules

- Audio thread: no allocation, locks, file access or logging. New audio code gets a test under `test::AllocationGuard`.
- No real gear brand names, and nothing copied from the reference app but layout and workflow. The one exception is the name tables in `src/presets/NgrrImport.cpp` and `src/presets/At5pImport.cpp`, which have to name other programs' components to translate their preset files.
- Commit locally with `git -c user.name=naveenkash commit`, no AI credit lines. Don't push or create a remote without asking.
- Don't launch the standalone app or open audio inputs from tests or scripts: it writes to the user's real settings and raises a microphone prompt on their screen.

## Mistakes made here, and the rule each one left

1. **A number was shown that wasn't measured.** The mic and room meters were the cab's output split by the faders. The user asked for no estimates.
   *Rule:* if the UI shows a level, latency or time, measure it or read it from the source. If that costs CPU, pay it only while someone is looking. Never present a derived figure as a reading (this is why the audio page shows the driver's own latencies and no "round trip" total).

2. **Bypass ignored latency.** A bypassed block returned its input untouched while the paths beside it were still padded for its latency, so it sat early.
   *Rule:* anything that reports latency must have that latency in every state: on, off and mid-fade. Test parallel paths with an impulse and check that it lands on the same sample in each state.

3. **State was sized once from a value that changes later.** The bypass delay line was allocated from `latencySamples()` at compile time; a capture reports its latency only after it loads. `Schedule::stale()` only looked at grouped paths.
   *Rule:* when caching something derived from a block's `latencySamples()`, sample rate or loaded file, add it to the staleness check in the same change, and test "value changes after compile".

4. **A measurement ran before the thing it measured was ready.** DI auto-align looped a fixed number of blocks and sometimes measured before the cab's impulse response was playing, returning 0. The test passed most runs.
   *Rule:* wait on a condition (`Block::isSettled()`), not on a count or a sleep. Bound the wait by time, and return a distinct error when it runs out. Run a new timing-dependent test at least five times before trusting it, and at 44.1 and 96 kHz as well as 48.

5. **A paused processor restarted with old contents.** The meter convolvers, when idle, still held the previous impulse response and history; the capture amp's dry delay line did the same when Mix came back off 100%.
   *Rule:* anything that stops being fed (a gated tap, a delay line used only in some modes) must be reset when it starts again, and must not report until it has caught up.

6. **A default was fixed in one place and came back by another route.** First run was changed to open one input (two inputs halve a guitar into a mono rig), but switching driver reopened JUCE's two-input default.
   *Rule:* when overriding a library default, find every call that can reapply it (here: first run, device change, driver change) and route them all through one function.

7. **Stretching is linear; re-levelling is not.** `IrCabBlock::stretch` renormalises level, so parts of an impulse response stretched one by one don't sum to the stretched whole.
   *Rule:* to process parts that must still sum to a whole, split linear steps from gain steps and apply the whole's gain to every part.

8. **Two drawn parts rotated about different points.** The mic stand and the mic body each had their own `transform-origin`, so they came apart; the overhead drop ended in mid-air.
   *Rule:* things that are one object are one element (or one SVG group) with one transform. Look at the screenshot at 1.5x or more before calling UI work done; a thumbnail hides gaps.

9. **A test checked something easier than the claim.** A sine's peak was read from the last 32-sample block, which is less than a cycle; "shares the level evenly" tested the estimate's arithmetic, not the signal.
   *Rule:* write the test from what the user would notice (this channel alone equals its meter; the guitar comes out at its own level), with windows long enough to hold what is being measured.

10. **Work was repeated on every step of a drag.** The meter setup mixed a three-second impulse response on each mic move even when the result wasn't used.
    *Rule:* anything on the path of a knob or drag (25 rebuilds a second) computes only what the current settings need. Check the early-outs before the expensive call, not after.

11. **Reported more than was tested.** Browser-preview checks use a mock engine; a device test with a made-up interface is not a guitar through a real one.
    *Rule:* in every report say which of these a claim rests on: unit test, mock UI, real device on this Mac, or not tested. Benchmark differences under about 0.5% of a core between runs are noise on this machine: compare against a stashed build before blaming or crediting a change.

12. **Only one build type and one compiler were ever tested.** The first push to GitHub failed four ways: GCC's stricter `-Wshadow`, a newer Clang warning, the WebView2 SDK missing on Windows, and tests that only failed in Release (a threshold tuned in Debug) or on a slow machine ("settled" judged by an impulse response's length, which doesn't change when a mic moves; a fixed sleep before reading the tuner).
    *Rule:* run `ctest` in `build-release` as well as `build`. A readiness check must tell the new thing from the old one of the same size (`IrCabBlock::Stamp`), and must be false while work is still queued. After pushing, look at the Actions run before calling it done.

13. **A test passed on silence.** With Bass at 0 the amp's tone filter was unstable and the amp put out nothing; "bass at 10 is louder than bass at 0" was true of nothing at all. It was found by rendering an imported preset, not by the suite.
    *Rule:* a "lower than" or "quieter than" check needs a floor as well (finite, and above a level a player would hear). Test every knob at both end stops, not only in the middle. Render any new preset source (import, factory, converter) to audio and look at its level before trusting it.

## Before saying a change is done

1. `tsc`, vitest, Vite build, C++ build, `ctest` twice, and `ctest --test-dir build-release` too.
2. Sanitizer suite for anything touching audio or threads.
3. Benchmark for anything in `process()`.
4. Screenshot at zoom for anything visual.
5. In the report: what was verified and how, and what was not tested. (There is no progress log in the repo; `ARCHITECTURE.md` is the only document, so update it when the design changes.)
