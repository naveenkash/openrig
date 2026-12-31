# Tests

- A bug fix starts with a test that fails without it.
- One file per topic. Helpers that two files share are in `support/` (`RigFixtures.h`, `RackFixtures.h`…); one file's own stay in it.
- Tests that depend on the wall clock carry the `[clock]` tag and run alone.

## Mistakes made here, and the rule each one left

- **A measurement ran before the thing it measured was ready.** DI auto-align looped a fixed number of blocks and sometimes measured before the cab's impulse response was playing, returning 0. The test passed most runs.
  *Rule:* wait on a condition (`Block::isSettled()`), not on a count or a sleep. Bound the wait by time, and return a distinct error when it runs out. Run a new timing-dependent test at least five times before trusting it, and at 44.1 and 96 kHz as well as 48.
- **A test checked something easier than the claim.** A sine's peak was read from the last 32-sample block, which is less than a cycle; "shares the level evenly" tested the estimate's arithmetic, not the signal.
  *Rule:* write the test from what the user would notice (this channel alone equals its meter; the guitar comes out at its own level), with windows long enough to hold what is being measured.
- **Only one build type and one compiler were ever tested.** The first push to GitHub failed four ways: GCC's stricter `-Wshadow`, a newer Clang warning, the WebView2 SDK missing on Windows, and tests that only failed in Release (a threshold tuned in Debug) or on a slow machine ("settled" judged by an impulse response's length, which doesn't change when a mic moves; a fixed sleep before reading the tuner).
  *Rule:* run `ctest` in `build-release` as well as `build`. A readiness check must tell the new thing from the old one of the same size (`IrCabBlock::Stamp`), and must be false while work is still queued. After pushing, look at the Actions run before calling it done.
- **A test passed on silence.** With Bass at 0 the amp's tone filter was unstable and the amp put out nothing; "bass at 10 is louder than bass at 0" was true of nothing at all. It was found by rendering an imported preset, not by the suite.
  *Rule:* a "lower than" or "quieter than" check needs a floor as well (finite, and above a level a player would hear). Test every knob at both end stops, not only in the middle. Render any new preset source (import, factory, converter) to audio and look at its level before trusting it.
- **A test asked for sound before the files had loaded.** The gear-swap test ran for 0.78 s and the cab took 0.8 s to load in the sanitizer build, so it failed about half the time there and never in Debug.
  *Rule:* the wait in the rule above also applies to stress tests. Run a new threaded test ten times in the sanitizer build.
- **The reference was wrong, not the amp.** The script that solves a drawing counted the tubes' grid capacitance twice, so the app looked 4 dB too bright at 8 kHz; another run varied the wrong tube constant because the arguments were given by position; and once a stale binary repeated old differences after the reference rows were regenerated.
  *Rule:* when the app and its reference disagree, compare one stage at a time before changing either. Pass constants by name. Rebuild before every comparison, and print one number that must have changed to show the new build is the one running.
- **A threshold was moved to make a test pass.** "Taps give under 0.6 times the gain" became 0.7 when the screen law changed.
  *Rule:* a limit in a test is a printed figure or a measured one with its source beside it. If the model changes and the limit no longer holds, find out which is wrong before touching the number.
- **An amp matched its drawing and not the real amp.** Bramble passed every circuit test while breaking up 15 dB of level too early: the tests solved the same drawing with the same wrong pot, so they agreed with it.
  *Rule:* a reference worked out from the same reading as the model proves the arithmetic, not the reading. An amp from a drawing also needs one figure that comes from a real amp (`tests/test_amp_real.cpp`), and a row in `SOURCES.md`, Against real amps, that says so when none was found.
- **A reference row was solved at the wrong knob position.** Amberline's "Volume at 7" row gave the solver 0.29 of the pot's track, where an audio pot passes 0.37 at 7; the amp passed inside the margin until the bright capacitor shrank and the pot started to matter.
  *Rule:* the run that makes reference rows takes knob numbers and converts them with the same taper table the amp uses, never a share typed by hand; keep that run as a script beside the solver.
- **A small-signal row was checked with a note that was not small.** Two amps were played 2.2 mV against rows solved for a vanishing signal; with Presence at 10 that is tens of volts at the speaker, where the circuit itself gains over 1 dB more. One amp looked 1.2 dB off, the other got a wider margin at 8 kHz to cover it.
  *Rule:* before comparing with a small-signal solve, halve the test level and see that the reading does not move by more than a tenth of the margin. A margin widened for one row is a finding to chase, not a setting.
- **A reference run was started with a half-made change in its script.** The run that holds the small tubes' supplies still dropped their two 10k resistors, and its rest current was taken from the other arrangement; the first rows came out plausible. It was caught by printing the rest voltages of both arrangements side by side.
  *Rule:* after changing a reference script, print its rest voltages and one small-signal row and see that they are the ones already on record before starting a long run.
- **A small-signal row was read below what a float can hold.** Dustbowl's rows were played at 0.22 mV; with Volume at 2 and Tone at 0 the 8 kHz reading came out 0.2 dB high and moved with the level, and looked like a fault in the amp.
  *Rule:* the halving check is made at the quietest setting in the table as well as the loudest: if a tenth and ten times the level disagree, the level is too low, not the amp wrong.
- **A small-signal row was checked with a note too small.** Redline with its Output Master at 10 was played 4 µV so that little came out of the speaker; that few steps of the tubes' tables made the reading wander by 0.5 dB from one pitch to the next, and it looked like a fault at 2 and 4 kHz.
  *Rule:* the note for a small-signal row has a floor as well as a ceiling (10 µV at the socket here). Halve it and double it: the reading must not move either way.
- **A constant in a reference script was typed before the run that gives it.** The lamps' diode law was first written with likely figures so the script would load, with the fit still to run.
  *Rule:* the rule for an amp's entry holds for its reference too: a fitted constant is printed by the script that fits it, beside the sheet's points, and typed in only from that print.
