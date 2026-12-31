# OpenRig: rules for working in this repo

Read `ARCHITECTURE.md` for how the code fits together. The folders have their own rules: `src/CLAUDE.md` (C++), `src/ui/CLAUDE.md` (interface), `tests/CLAUDE.md`. Read the one for the folder you are changing.

## Commands

- **After every change: `scripts/check.sh`** (seconds: formatting, structure, lint, types, UI and site tests). `scripts/format.sh` fixes the formatting.
- npm is one workspace: `npm ci` at the root. `npm run dev:ui` is the interface with a mock engine, `npm run dev:site` the landing page (port 5188).
- C++ (the UI is baked in): `cmake --build build`, then `ctest --test-dir build -j8`, or one tag: `./build/tests/openrig_tests "[cab]"`.
- After changing any gear's parameters or what a slot takes: `OPENRIG_UPDATE_CATALOG=1 ./build/tests/openrig_tests "[generated]"`.
- Sanitizer: `cmake --build build-asan --target openrig_tests && ASAN_OPTIONS=detect_leaks=0 ./build-asan/tests/openrig_tests`.
- Benchmark (run alone, nothing else building): `cmake --build build-release --target openrig_bench && ./build-release/bench/openrig_bench`.
- App window and plugin formats: `scripts/ui-selftest.sh build Debug`, `scripts/validate.sh build Debug`.
- Release app: `cmake --build build-release --target OpenRig_Standalone`.

## Writing code

- Read the code around a change first, and look for a helper that already does it. One fact lives in one place.
- Do what was asked. No options, layers or fallbacks for needs nobody has.
- Files stay under 500 lines and functions under 80 (150 for a component). `scripts/structure-baseline.json` lists what was bigger before the rule: it may only shrink, so run `scripts/check-structure.mjs --update` after making something smaller, and never to get a change past the check.
- A refactor doesn't change behaviour, and is its own commit.
- Names say what a thing is in a player's words. No dead code, no commented-out code.

## Rules

- Gear has OpenRig's own name, type and artwork: no brand names or logos in them, and nothing copied from the reference app but layout and workflow. Which real product a circuit follows is said in one place, `src/gear/BasedOn.cpp`, and shown as "Based on ..." with the trademark notice (`TRADEMARKS.md`, and About in the app). List a product there only if the model was matched to its published circuit or data. Otherwise brands are named only in `src/presets/NgrrImport.cpp` and `src/presets/At5pImport.cpp`, which translate other programs' preset files.
- Commit locally with `git -c user.name=naveenkash commit`, no AI credit lines. Don't push or create a remote without asking.
- Don't launch the standalone app or open audio inputs from tests or scripts: it writes to the user's real settings and raises a microphone prompt on their screen.

## Before saying a change is done

1. Any change: `scripts/check.sh`. For an interface-only change that is enough, with a look at the screen; the C++ checks wait until a push.
2. C++: build with no warnings, `ctest` in `build` twice and in `build-release`.
3. Audio or threads: the sanitizer suite. Anything in `process()`: the benchmark.
4. Anything visual: a screenshot at zoom.
5. After a push: look at the Actions run.
6. In the report: what was verified and how, and what was not tested. `ARCHITECTURE.md` is the only design document: update it when the design changes.

- **Reported more than was tested.** Browser-preview checks use a mock engine; a device test with a made-up interface is not a guitar through a real one.
  *Rule:* in every report say which of these a claim rests on: unit test, mock UI, real device on this Mac, or not tested. Benchmark differences under about 0.5% of a core between runs are noise on this machine: compare against a stashed build before blaming or crediting a change.
- **A helper's work was reported without looking at it.** Two helpers stopped on a usage limit; the report said neither had changed anything, and one had eleven changed files and a new test in its worktree.
  *Rule:* before saying what a helper or another session did, run `git status` and `git log` in its worktree. Its own summary, or its silence, is not the state of the files.
